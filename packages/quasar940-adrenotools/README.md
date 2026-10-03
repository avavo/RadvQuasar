# Pacotes Quasar adrenotools

Atualizado em 2026-10-03. Cada pasta versiona metadados/instruções; ZIP/SO
de build não devem entrar automaticamente no Git. Importar um ZIP e selecionar
o driver são ações distintas da sua existência em Downloads.

| Variante | Papel / estado | Referência |
| --- | --- | --- |
| 0022 / v0.2.2 | Série consolidada; Cuphead puro falhou | [Evidência](../../data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md) |
| diag6-hang | Diagnóstico; progresso de gameplay registrado, não fix isolado | [Metadados](diag6-hang/meta.json) / [resultados](../../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md) |
| **visual5 / v0.2.3** | **Pacote atual.** 0022 + 0023 (hang) + 0024 (driverID Samsung sob o Wrapper): Cuphead correto e sem DEVICE_LOST no Ludashi de fábrica; regressão 220/220 | [Guia](visual5/README.md) / [resultados](../../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md) |
| visual1–visual4 | Diagnósticos da bisseção do Cuphead (omissão/dump, estado/descriptors, constantes, textura); substituídos pelo visual5 | [visual1](visual1/README.md), [visual2](visual2/README.md), [visual3](visual3/README.md), [visual4](visual4/README.md) |
| 0023 proposto | Workaround de hang; entra no visual5 | [Patch e validação](../../quasar/radv-integration/mesa-26.3-devel/fix-hang-940-20261003/README.md) |
| 0024 proposto | driverID Samsung sob o Wrapper; entra no visual5 | [Patch e validação](../../quasar/radv-integration/mesa-26.3-devel/wrapper-driver-id-20261003/README.md) |
| 0017–0019 e diag1–diag5 | Histórico; não selecionar como “último” por este índice | [Histórico de pacotes](../../archive/documentation/packages/adrenotools-through-2026-10-01.md) |

Layout adrenotools: `meta.json` + `vulkan.quasar.so` na raiz do ZIP.
API mínima e identidade são definidas pelos metadados da variante. Conferir
evidência do cenário, não interpretar versão do nome como compatibilidade.

[Investigação 0.2.3](../../docs/investigations/cuphead-0.2.3/README.md) ·
[build](../../quasar/BUILDING.md).
