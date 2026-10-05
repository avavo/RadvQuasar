# Documentação Quasar

Este diretório concentra informação vigente e índices. Relatos antigos ficam
em `archive/documentation/`, separados da leitura do dia a dia.

| Procurando | Entrada |
| --- | --- |
| Estado vigente | [current-status](current-status.md) |
| Geom8 / BCn interno corrigido | [0030/0031](../quasar/radv-integration/mesa-26.3-devel/bcn-decode-20261005/README.md), [540 casos](../data/devices/SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md) |
| FPS / perf1 experimental | [Medições e limites](../data/devices/SM-S926B/2026-10-05-performance-0031-29/RESULTS.md), [A/B separado](../packages/quasar940-adrenotools/perf1/README.md) |
| Lt2 com mais FPS que geom7 | [Diferenças do guard e marcadores; causa ainda OPEN](investigations/rdr2-vulkan/geom7-vs-lt2.md) |
| 0.2.5 / geom2 (sondas PASS; RDR2 FAIL) | [0025](../quasar/radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md), [fechamento nativo](../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md) |
| RDR2 / ERR_GFX_STATE (causa física OPEN) | [Investigação](investigations/rdr2-vulkan/README.md), [hang/reset capturado](../data/devices/SM-S926B/2026-10-05-rdr2-diag1-20/RESULTS.md) |
| RDR2 diag3 / comparação com 920 old | [Captura e limites](../packages/quasar940-adrenotools/rdr2-diag3/README.md), [build/controle/entrega](../data/devices/SM-S926B/2026-10-05-rdr2-diag3-capture-22/RESULTS.md) |
| BC1–BC3 / revisão prioritária | [120 pares exatos com camada original](../data/devices/SM-S926B/2026-10-04-bcn-native-closure-18/RESULTS.md), [camada experimental, sem substituir a original](../packages/bcn-layer/EXPERIMENTAL.md) |
| Geom3 / BCn experimental opt-in | [Ativação do companion](../packages/quasar940-adrenotools/geom3/README.md), [estado compute PASS / matriz final interrompida](../data/devices/SM-S926B/2026-10-04-geom3-bcn-19/RESULTS.md) |
| Cuphead 0.2.3 (resolvido) | [Investigação](investigations/cuphead-0.2.3/README.md), [resultados](../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md) |
| Investigações | [Índice](investigations/README.md) |
| Organização e caminhos | [Mapa](repository-layout.md) |
| Contratos do módulo | [Docs técnicas](../quasar/docs/README.md) |
| Compilação e patches | [Build](../quasar/BUILDING.md), [série Mesa](../quasar/radv-integration/mesa-26.3-devel/README.md) |
| Resultados | [Dados por aparelho](../data/devices/README.md) |
| Referências | [Comparações](references/README.md) |
| Política de prova | [Validação e evidência](validation-and-evidence.md) |
| Arquitetura histórica | [Capítulos](architecture/README.md) |
| Resumos antigos | [Arquivo](history/README.md) |
| Manutenção | [Auditoria](maintenance/2026-10-03-repository-audit.md) |

Datas antigas não invalidam um contrato técnico; mas um “estado atual” antigo
não deve competir com o resumo vigente. Não criar novos arquivos STATUS.
