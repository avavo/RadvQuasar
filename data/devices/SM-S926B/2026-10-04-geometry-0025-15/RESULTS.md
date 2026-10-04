# 0.2.5 — geometria do 940 (0025), SM-S926B, 2026-10-04

**Snapshot geom1:** os dois FAIL abaixo foram corrigidos depois no
[fechamento geom2](../2026-10-04-geometry-0025-closure-16/RESULTS.md).
Números e logs desta rodada preservados sem reclassificação retroativa.

Alvo da 0.2.5: compatibilidade ampliada (DXVK ≤ 2.0, DX11, DX12, Vulkan). Esta rodada
cobre o que o D3D10/11 usa além do VS/PS: stream output, geometry shaders, tessellation,
DrawAuto e queries. Patch: [0025](../../../../quasar/radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md).

Build: visual5 (0001–0022 + 0023 + 0024) + 0025. ICD completo sha256 `8bfb674d…6384bfd`;
pacote de teste `AMD_RADV_Quasar_v0.2.5_geom1.zip` (sha256 `d34914e2…f51aaf`, `.so`
stripado `94a2751a…95b45e8`), revalidado no aparelho com 6 casos.

## Resultados

### P7.2 (`vk-dxvk-probe`, [raw/p72](raw/p72))

| Caso | stock | visual5 | 0025 |
| --- | --- | --- | --- |
| xfb | PASS 128 B, query 8/8 | FAIL 0 B, `VK_NOT_READY` | PASS, vértices idênticos ao stock |
| xfb_resume | PASS 192 B | FAIL | PASS, vértices idênticos ao stock |
| robust/null buffer, texel, image; descriptor_array_dynamic | PASS | PASS | PASS |

### Geometria (`vk-geom-probe`, [raw/geometry](raw/geometry))

`gpu` = comparação do prefixo de 60 bytes de `/sys/kernel/gpu/gpu_info`
antes/depois de cada processo (GHG/GPF/GTO no layout observado). Não é
comparação integral de todos os contadores. Os logs não substituem um CTS.

| Caso | stock | visual5 | 0025 |
| --- | --- | --- | --- |
| gs_xfb (GS 1→2 pontos, XFB) | PASS | FAIL, gpu mudou | PASS |
| gs_streams (2 streams, 2 buffers) | PASS | FAIL, gpu mudou | FAIL: dados incorretos e query0=4/8 (esperado 8/8), query1=16/16; PASS 5/5 em wave64 relatado na investigação, sem os cinco raws aqui |
| draw_auto | PASS | FAIL (0 B), gpu mudou | PASS |
| pipestats (com e sem GS) | PASS | FAIL: `vkQueueSubmit` −4 (BO GDS) | PASS |
| primgen | SKIP (sem a extensão) | FAIL: `vkQueueSubmit` −4 (BO GDS) | PASS |
| gs_render (13 quads via GS) | PASS `0448ae45` | FAIL, nada desenhado, hang | PASS `0448ae45` (idêntico) |
| tess_render | PASS `a6558265` | FAIL, nada desenhado, hang | PASS `a6558265` (idêntico) |
| tess_xfb (TES com XFB) | PASS | FAIL, hang | PASS |
| tess_gs_small | PASS | FAIL, hang | PASS |
| tess_gs_amp (GS instanciado ×8, 64 vértices) | PASS | FAIL, hang | FAIL: dados errados, sem hang |

0025: 8/10, nenhum caso altera o prefixo monitorado dos contadores. visual5:
0/10, oito alteram. `primgen` passa contra o gabarito da sonda, não contra
Samsung (SKIP). `gs_render`/`tess_render` têm pixels e hashes iguais ao stock;
os casos XFB comparam dados de buffers, não imagens.

### Regressão do Nível 1 ([raw/regression](raw/regression))

`run-vertex-regression-device.sh`: 220/220 iguais à referência 0019, triângulo 3/3,
opaque, nativeDMA, AHB, memória de imagem; 5 SKIPs (D24/X8D24, MSAA 8×) como antes;
contadores estáveis. O wave32 nos estágios de geometria não mudou nenhuma imagem.

## Como cada causa foi isolada

1. **XFB:** a sonda falhava no visual5. O mapa `m2` não tem `VGT_STRMOUT_*` e tem os
   contadores do GFX11. Captura de IB e shader do stock: NGG + `ds_ordered_count` +
   `ds_add_gs_reg_rtn`, sem BO de GDS/OA. O primeiro build (0025a) com os caminhos GFX11
   passou de primeira (xfb e xfb_resume idênticos ao stock).
2. **GS:** gs_render travava no visual5 e no 0025a. O disassembler mostrou o NGG GS do stock
   em wave32. `RADV_PERFTEST=gewave32` deu imagem idêntica ao stock e nenhum hang. Os knobs
   antigos (`THDS`, `PRIMAMP`, `GSICNT`, `GSOUTPRIM` com os valores do stock) e o subgrupo
   de uma wave **não** resolveram. Um build de diagnóstico gravou via XFB os campos do
   `gs_tg_info`/`merged_wave_info` do hardware (16/16/0/1 no gs_xfb), corretos.
3. **Tessellation:** travava com e sem GS, em wave32 e wave64. `OFFCHIP_BUFFERING` por SE
   não mudou nada. O HS do stock sobrescreve s0/s1 com o próprio ponteiro antes de carregar
   os descritores de ring; o RADV depende de s[0:1] = tabela de rings. Emitir o ponteiro
   em `SPI_SHADER_PGM_LO/HI_HS/_GS` (como no GFX11) fez tess_render ficar idêntico ao stock.
4. **Queries:** `pipestats`/`primgen` no visual5 morrem no submit ao alocar o BO de GDS
   (domínio 8); o kernel do 940 não tem GDS.
5. **`VGT_GS_MAX_VERT_OUT`:** leitura do código; o hack do 940 escrevia o registrador sem
   o tracker, então a escrita do GS podia ser pulada após um draw sem GS. Não há caso
   dedicado; coberto pela regressão e pela suíte.

## Ferramentas novas

- `quasar/tools/vk-geom-probe.c` e `quasar/tests/graphics/geom/*` (shaders da sonda).
- `quasar/scripts/run-geometry-device.sh` (roda a sonda e registra os contadores de GPU).
- `quasar/scripts/gfx11-disasm.py`: disassembler GFX11 mínimo a partir de `aco_opcodes.py`.
- `quasar/tools/android-amdgpu-ib-capture.c`: domínios dos BOs no log; BOs indexados por
  (fd, handle) e offsets de mmap reaproveitados resolvidos. Sem isso, os IBs do ICD não
  resolviam (o ICD abre o DRM duas vezes).

## Limites

Não testado em jogo. `gs_streams` em wave32 e `tess_gs_amp` estão OPEN (ver README do
0025). Mesh/task shaders não foram tocados. Nada aqui é PASS de CTS.

`RADV_XCLIPSE_GE_WAVE64=1` não é fallback geral: reintroduz o modo que trava
GS comum com rasterização. O resultado positivo para dois streams não torna
essa configuração segura para jogos.

## Revisão documental e de entrega (2026-10-04)

Logs conferidos sem repetir GPU/jogos. Corrigidas duas afirmações do resumo:
queries de `gs_streams` não são todas corretas; o erro de submit das queries
no visual5 é −4 (`VK_ERROR_DEVICE_LOST`) após falhar BO GDS, não −2.

Replay estendido 0001–0022 + 0023 + 0024 + 0025: **PASS, 25 patches/108
arquivos**, igualdade com a fonte `mesa263-visual5-src` após normalizar LF.
[Manifest](replay-geom1.json). O primeiro check apontou o cache diagnóstico
antigo `mesa263-p71b-src` e corretamente rejeitou a diferença; a fonte não foi
modificada para forçar o PASS.

[Pacote e limitações](../../../../packages/quasar940-adrenotools/geom1/README.md).
SOs/ZIPs e dumps privados não são publicados neste commit.

Verificações host desta revisão:

- 53 testes Python focados de parsers/verificadores/navegação PASS; não é
  toda a suíte legada nem repetição de testes GPU.
- Probe de geometria e interpositor de IB recompilados com NDK r29/API34,
  `-Wall -Wextra -Werror`; no probe, supressões das três categorias já usadas
  pelos helpers (`missing-field-initializers`, `unused-function`,
  `unused-but-set-variable`). Nenhuma nova execução no aparelho.
- 12 shaders `graphics/geom` + `graphics/dxvk/xfb.vert`: compilação glslang
  e `spirv-val --target-env vulkan1.1` PASS (13/13).
- Disassembler: checagem de sintaxe Python PASS; não valida a decodificação
  completa da ISA. Ele continua ferramenta exploratória.
- Logs: contagem revalidada de 8 PASS/2 FAIL de geometria, 9 PASS de P7.2 por
  driver e resumo de 220 imagens Quasar iguais. Não refiz os pixels na GPU.
- ZIP local íntegro, dois arquivos raiz, `meta.json` igual ao versionado;
  tamanho do SO 18.263.840 bytes. Não demonstra seleção/execução em jogo.
- Auditoria Markdown sem links locais quebrados; mirror confirmado como
  junction do canônico. Histórico e arquivos brutos preservados.
