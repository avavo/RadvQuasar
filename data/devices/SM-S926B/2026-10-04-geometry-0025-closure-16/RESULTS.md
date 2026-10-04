# 0025 / geom2 — alinhamento LDS e auditoria de capacidades

SM-S926B / Xclipse 940, 2026-10-04. Mesa `26.3.0-devel`, base
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`; sem root, ADB.
Continuação da [rodada geom1](../2026-10-04-geometry-0025-15/RESULTS.md).
**Fechados os dois casos pendentes das sondas; jogos no S926B NOT TESTED nesta sessão.**

## Causa e correção — PROVEN no reproducer

`gs_streams` e `tess_gs_amp` deixavam o ring ESGS com tamanho múltiplo de 4,
mas não de 8 bytes. Esse tamanho é também a base do armazenamento de saída
GS/scratch em LDS. Em wave32, `ac_nir_repack_invocations_in_workgroup`
carrega as contagens de até oito waves com `nir_load_shared(..., 64,
align_mul=8)`, emitido como `ds_read_b64`. O endereço entregue não satisfazia
o alinhamento declarado. Em wave64, a leitura de compactação é de 32 bits,
o que explica por que mudar a wave parecia contornar dois streams.

| Caso | Base anterior | Base corrigida |
| --- | --- | --- |
| GS dois streams, 85 entradas × 20 B | 1700 (mod 8 = 4) | 1704 |
| Tess + GS instanciado, 3 entradas × 20 B | 60 (mod 8 = 4) | 64 |

Diagnóstico temporário gravou `export_seq`, `emit_prim`, `gen_prim` e
`primflag` nos buffers, sem depender da condição de emissão quebrada.
As flags reais eram 5/0 como esperado, mas o índice tinha valores como
`UINT32_MAX`/161 e contagens como 177/403. Outra captura confirmou IDs de
wave/subgrupo e número de vértices coerentes: 0/1/24 e 0/2/64.
Os logs diagnósticos são **FAIL intencional** contra o gabarito original;
não são uma validação dos dados normais.

Menor A/B: em `src/amd/vulkan/radv_shader_info.c`, apenas:

```c
out->esgs_ring_size = align(info.esgs_lds_size * 4, compiler_info->hw.gfx11_ge ? 8 : 4);
```

Isso reserva o padding, comunica a base alinhada ao shader e inclui os
bytes na alocação LDS existente. O restante do 0025 foi preservado.
Só afeta o 940 com `gfx11_ge`; não muda wave32, tamanho lógico dos outputs,
modo de subgrupo, compilador geral, Wrapper ou Vulkan capabilities.

Hipóteses testadas e não adotadas: usar GFX11 no cálculo inteiro de
subgrupo não corrigiu os casos; ACO `noopt,nosched,forcewaitcnt` também não.
Instrumentação `QUASAR_DIAG_GS_*` retirada da fonte/ZIP final.
Não afirmamos uma regra microarquitetural geral para leitura LDS desalinhada.
[Reprodução e instrumentação mínima](REPRODUCE.md), preservada fora da série.

## Validação no hardware

[Logs da bateria](raw/geometry/exits.txt), [repetições](raw/repeat/summary.txt),
[DXVK](raw/p72/exits.txt), [regressão](raw/regression/compare.txt).

| Bateria | geom2 | Controle / limite |
| --- | --- | --- |
| Geometria completa | **10/10 PASS** | Samsung 9 PASS + `primgen` SKIP; nesse caso o gabarito é a referência |
| `gs_streams` repetido | **20/20**, wrong=0, queries 8/8 e 16/16 | Mantido wave32 |
| `tess_gs_amp` repetido | **20/20**, wrong=0, 256 B | Mantido GS ×8 / max_vertices=64 |
| `gs_render` repetido | **20/20**, wrong_pixels=0, hash `0448ae45` | Sem retorno ao wave64 que travava |
| DXVK/P7.2 | **9/9 PASS** em Quasar e Samsung | XFB/resume, robust/null buffer/texel/image, descriptor array |
| Level 1 | **220/220 byte-idênticos ao Quasar 0019** | Não confundir com 220/220 stock; cinco SKIPs históricos |
| Triângulo / imports / AHB / image-memory | PASS nos controles da regressão | Guardas verificadas pelos probes |

Contadores **completos**, comparados antes/depois: `GHG_S=34`, `GPF_S=12`,
`GTO_S=22`, demais campos zero, **sem incremento**. São valores anteriores,
não novos erros desta sessão. O runner de geometria agora recusa jogos,
registra o arquivo inteiro e interrompe se contadores mudarem ou houver timeout.
Uma falha numérica sem erro GPU permanece registrada e torna o runner FAIL.

## Vulkan 1.4 e requisito de 227 extensões

Sonda [vk-capabilities-probe.c](../../../../quasar/tools/vk-capabilities-probe.c),
sem comandos GPU. Consulta Properties e Properties2, enumera/sorta extensões,
verifica duplicatas e compara com o contrato solicitado (227).

| Caminho real | API do dispositivo | Extensões de dispositivo | Resultado |
| --- | --- | --- | --- |
| ICD geom2 direto, sem Winlator | **1.4.363** | **223** | Vulkan 1.4 PASS; contrato 227 FAIL |
| Loader + Wrapper do Ludashi | **1.4.363** | **209** | Idem |
| Loader + Wrapper + camada BCn | **1.4.363** | **209** | Idem |

Properties/Properties2 concordam; sem duplicatas. O loader do launcher
reporta versão de instância 1.4.315; o ICD direto, 1.4.363. Não são a mesma
consulta. `driverVersion` do meta.json não é a evidência da API: a sonda é.

[Listas](raw/capabilities/) e [diferença exata](raw/capabilities/wrapper-diff.json): o Wrapper remove 23 extensões
anunciadas pelo ICD e acrescenta 9 (saldo −14). Entre as removidas estão
extensões novas de Mesa, incluindo maintenance8–11 e descriptor_heap.
Entre as adicionadas estão swapchain/present e ASTC. Seu binário possui
`wrapper_filter_extensions`, `wrapper_device_extensions` e
`wrapper_forced_extensions`; a diferença é consistente com transformação
nessa fronteira. As três listas foram medidas, não inferidas. Não isolamos
quais entradas dependem do driverID no Wrapper; o 0025 não muda a tabela do ICD.

**OPEN:** não existe prova de 227 em nenhum caminho medido. Sem uma lista
nominal de referência não há quatro extensões específicas a implementar
para completar 223. Não habilitamos extensões fictícias, não duplicamos
nomes e não alteramos o Wrapper/launcher. O ICD pode manter sua API 1.4,
mas não impor uma lista idêntica a qualquer Wrapper de terceiros. CTS e
conformidade integral Vulkan 1.4 não são alegados.

UUID de cache mudou de `cceb57ed733a6647eff9597e575ee055` (geom1) para
`897bf230bb2c7f9b006ce412f7f2eeb9` (geom2): o build novo não reutiliza os
shaders do layout antigo. Nenhum cache de jogo foi apagado.

## Reprodução e entrega

[0025 revisado](../../../../quasar/radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md):
12 arquivos Vulkan; só `radv_shader_info.c` acrescentado ao patch nesta sessão.
Replay estendido **25 patches / 109 arquivos PASS**: [manifest](replay-geom2.json).
`ac_nir_lower_ngg_gs.c` final coincide com a série, sem o diagnóstico temporário.

Fechamento host: **53/53 testes focados PASS** (auditoria, controles GPU,
logger e parsers de diagnóstico/prolog/VOPD/layout), navegação **0 links
quebrados** e **0 links próprios/históricos quebrados**. Não é descoberta
Python completa nem validação de todos os testes legados. `git diff --check`
limpo; patch diagnóstico preservado também passa em `git apply --check`.

Pacote [geom2](../../../../packages/quasar940-adrenotools/geom2/README.md):
`AMD_RADV_Quasar_v0.2.5_geom2.zip`, 4.388.010 B,
SHA256 `35b0fdaa3696f0deeaf500247ba4e0480e082db61acd34e9139d906ba3e97c8a`.
SO stripado, SHA256
`bf7e115d4cf45884f66fb4853762aaf368861102fe5f6a92375b2c5fea9417ff`.
ZIP copiado para Downloads do PC e Download do telefone; hash do telefone conferido.
Não instalado automaticamente nem usado em jogo.

Continuam **NOT TESTED nesta sessão**: jogos/FPS no S926B, mesh/task, outras combinações
de GS/streams/tessellation, DX12/Vulkan gerais e CTS. O fechamento é dos
casos pendentes do 0025, não de toda a milestone 0.2.5. Wave64 permanece
controle diagnóstico inseguro para GS rasterizando.

## Relato externo recebido durante o fechamento

RDR2 em **outro aparelho**, Vulkan nativo: `ERR_GFX_STATE` no geom1 e também
no geom2. Segundo o usuário, geom2 rodou por mais tempo antes de falhar.
**FAIL relatado / causa OPEN**, não execução nossa nem controle instrumentado.
Modelo do aparelho e logs não fornecidos. O tempo maior não prova a causa
nem valida estabilidade do jogo. Logs externos indisponíveis; o usuário
pretende testar localmente depois. [Revisão estática do caminho Vulkan/GFX](../../../../docs/investigations/rdr2-vulkan/README.md)
concluída, sem atribuir causa a partir do nome do erro ou aplicar patch especulativo.
