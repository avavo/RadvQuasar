# 0025 (PROPOSTO) — geometria do 940: só NGG, streamout GFX11, wave32 e ponteiro de rings

Aplicar depois de 0001–0022 + propostas 0023 e 0024 sobre Mesa `e1f3f372` (visual5). Doze arquivos
em `src/amd/vulkan`. Só atua no Xclipse 940 (`radv_physical_device::gfx11_ge`).
[Fechamento geom2](../../../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md) ·
[rodada inicial geom1](../../../../data/devices/SM-S926B/2026-10-04-geometry-0025-15/RESULTS.md).

## Problema

O 940 é mascarado como GFX10_3, mas o geometry engine dele é o do GFX11. O mapa de
registradores do kernel (`gc_10_4_0_*_m2.h`) não tem o estágio VS de hardware
(`SPI_SHADER_PGM_*_VS`), nem `VGT_GS_MODE`, nem os rings ESGS/GSVS, nem os registradores
`VGT_STRMOUT_*` do streamout legado. Os contadores de streamout existem, nos offsets do
GFX11 (`GDS_STRMOUT_*`, que o header chama de `SPI_STRMOUT_*`). O sgpu também pula o
setup de GDS/GWS/OA em `VANGOGH_LITE`, então não há memória GDS.

O RADV tratava o 940 como GFX10_3, e todo caminho que dependia disso estava quebrado:

| Caminho | Antes (visual5) |
| --- | --- |
| Transform feedback (stream output DX10/11) | VS legado + `VGT_STRMOUT_*` inexistentes: nada escrito, query `VK_NOT_READY` |
| GS com rasterização | NGG GS em wave64: nada desenhado e hang de GPU |
| Tessellation (qualquer) | HS e TES liam os descritores de ring de um s[0:1] lixo: nada desenhado, hang e page fault |
| Queries de estatística com GS / primitives generated | alocação de BO GDS falha (domínio 8); o log de `vkQueueSubmit` retorna −4 (`VK_ERROR_DEVICE_LOST`), não OUT_OF_DEVICE_MEMORY |
| DrawAuto (`vkCmdDrawIndirectByteCountEXT`) | sem contador de XFB, desenha 0 vértices |

## Evidência do driver da Samsung

- O shader de GS do stock com XFB usa `ds_ordered_count` (GDS) + `ds_add_gs_reg_rtn`, que
  é o streamout NGG do GFX11, sem BO de GDS/OA (todos os BOs do stock são GTT).
- Os shaders NGG do stock (VS, GS) e o HS rodam em **wave32** (`exec_lo`, `v_mbcnt_lo`,
  `thread_id = wave_id*32 + lane`).
- O HS do stock nunca lê o s[0:1] do hardware: sobrescreve s0/s1 com o próprio user SGPR
  (`USER_DATA_HS_0`) mais o PC alto antes de carregar os descritores de ring. No 940, como
  no GFX11, o endereço dos programas mesclados fica em `PGM_LO_LS`/`PGM_LO_ES` (movidos), e
  s[0:1] vêm de `SPI_SHADER_PGM_LO/HI_HS` e `_GS`. O RADV GFX10 usava
  `SPI_SHADER_USER_DATA_ADDR_LO/HI_*`.

Lidos com `quasar/scripts/gfx11-disasm.py` (disassembler mínimo gerado da tabela de
opcodes do ACO) e a captura de IB `quasar/tools/android-amdgpu-ib-capture.c`.

## Correção

- `gfx11_ge`: o 940 sempre usa NGG, como o GFX11 (sem fallback de VS/GS legado para XFB,
  tess+GS grande ou shader objects).
- Streamout: begin/end de XFB pelos registradores `GDS_STRMOUT_DWORDS_WRITTEN_*` (caminho
  GFX11), sem `radv_flush_vgt_streamout`, sem `VGT_STRMOUT_CONFIG`, sem OA. Tamanho do
  descritor de buffer de streamout como no GFX11 (tamanho 0 desliga).
- Contadores de query no shader em memória (`ngg_query_buf_va`, atômico global), não em
  GDS. Queries de XFB e primitives generated pelos caminhos GFX11; a contagem emulada de
  primitivas de GS (estatística de pipeline) é copiada da memória.
- `ge_wave_size = 32` no 940. `RADV_XCLIPSE_GE_WAVE64=1` volta ao wave64 para A/B.
- Ponteiro da tabela de rings em `SPI_SHADER_PGM_LO/HI_HS` e `_GS` (`radv_queue.c`).
- O hack de `VGT_GS_MAX_VERT_OUT` em `radv_emit_hw_ngg` passa a ser rastreado e não roda
  para GS real: a escrita não rastreada deixava o tracker obsoleto, e um GS depois de um
  draw sem GS podia rodar com `max_out_verts` (252).
- **Geom2:** `esgs_ring_size` alinhado a 8 bytes no 940, em `radv_shader_info.c`.
  O tamanho também é a base LDS de saída GS/scratch; em wave32 a compactação
  usa `ds_read_b64`. Bases de 1700/60 bytes não satisfaziam o alinhamento
  declarado e produziam índices/contagens corrompidos. Padding de 4 bytes
  resolve `gs_streams` e `tess_gs_amp`, sem mudar wave/subgrupo. Instrumentação
  temporária confirmou flags/IDs válidos e índices errados; retirada do pacote.

## Testes (SM-S926B, 2026-10-04)

- `vk-dxvk-probe` (P7.2): 9/9 PASS; XFB e XFB resume eram FAIL.
- `vk-geom-probe` (10 casos; stock pula `primgen`): **10/10 PASS**, nenhum
  altera os contadores completos. gs_render/tess_render têm pixels e hashes
  iguais ao stock; tess_xfb/tess_gs_small conferem dados de buffers, não imagens.
  No visual5: 0/10, oito com mudança de contadores de hang/page fault.
- `gs_streams`, `tess_gs_amp`, `gs_render`: **20/20 repetições de cada**, em wave32.
- Regressão do Nível 1: 220/220 idênticos à referência, triângulo 3/3, opaque/nativeDMA,
  AHB, memória de imagem, 5 SKIPs conhecidos, contadores estáveis.

## Limites e capacidades

- `gs_streams` e `tess_gs_amp`: **PROVEN nos casos corrigidos do geom2**;
  resultados FAIL do geom1 preservados na rodada inicial, não reescritos.
- Vulkan **1.4.363** medido no ICD direto e Wrapper Ludashi com/sem BCn.
  Requisito **227 extensões OPEN**: ICD 223, Wrapper 209. O 0025 não altera
  a tabela de extensões para inflar contagens; não garante a lista de terceiros.
- `RADV_XCLIPSE_GE_WAVE64=1` continua A/B, **não fallback seguro**:
  GS comum com rasterização pode voltar a travar. Não necessário para os dois casos corrigidos.
- Não testado localmente em jogo nesta rodada. RDR2/Vulkan teve FAIL externo
  em geom1/geom2, causa OPEN: [auditoria estática](../../../../docs/investigations/rdr2-vulkan/README.md).
  Shaders de mesh/task continuam no caminho GFX10_3 de queries.
- Revertidos por não ajudarem: subgrupo NGG GS de uma wave, `OFFCHIP_BUFFERING` por SE.
- No fechamento, cálculo inteiro de subgrupo como GFX11 e ACO conservador
  também não resolveram; a única alteração final nova é o alinhamento LDS.

## Reprodução e entrega

Pacote de teste [geom2](../../../../packages/quasar940-adrenotools/geom2/README.md):
`AMD_RADV_Quasar_v0.2.5_geom2.zip`, sem addons diag6/visual1–4. A série padrão
continua com 22 patches; `verify-mesa-series.py --through 25` compara **109 arquivos**
com a árvore `mesa263-visual5-src`: [manifest PASS](../../../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/replay-geom2.json).
Build/ordem no [guia](../../../BUILDING.md). Não usar o cache diagnóstico
`mesa263-p71b-src` como se fosse essa fonte.

Arquivos do patch: `nir/radv_nir_lower_abi.c`, `radv_cmd_buffer.c`,
`radv_device.c`, `radv_physical_device.c/.h`, `radv_pipeline_graphics.c`,
`radv_query.c`, `radv_queue.c`, `radv_shader.c/.h`, `radv_shader_info.c` e `radv_shader_args.c`,
todos sob `src/amd/vulkan/`. Nenhuma correção de compute próprio ou launcher.

O runner `run-geometry-device.sh` agora compara `gpu_info` inteiro, recusa
jogos e para após timeout ou alteração dos contadores. Não o executar em
loop sobre o visual5 conhecido por travar. `gpu=same` não substitui um CTS.
