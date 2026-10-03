# Pacotes Quasar adrenotools

Atualizado em 2026-10-03. Cada pasta versiona metadados/instruções; ZIP/SO
de build não devem entrar automaticamente no Git. Importar um ZIP e selecionar
o driver são ações distintas da sua existência em Downloads.

| Variante | Papel / estado | Referência |
| --- | --- | --- |
| 0022 / v0.2.2 | Série consolidada; Cuphead puro falhou | [Evidência](../../data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md) |
| diag6-hang | Diagnóstico; progresso de gameplay registrado, não fix isolado | [Metadados](diag6-hang/meta.json) / [resultados](../../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md) |
| **visual1 / v0.2.3-visual1** | Só Cuphead; compilado/ZIP existente, isolamento no jogo ainda sem registro | [Guia e limites](visual1/README.md) |
| 0023 proposto | Workaround recebido; nenhum novo pacote produzido nesta rodada | [Patch e validação delimitada](../../quasar/radv-integration/mesa-26.3-devel/fix-hang-940-20261003/README.md) |
| 0017–0019 e diag1–diag5 | Histórico; não selecionar como “último” por este índice | [Histórico de pacotes](../../archive/documentation/packages/adrenotools-through-2026-10-01.md) |

Layout adrenotools: `meta.json` + `vulkan.quasar.so` na raiz do ZIP.
API mínima e identidade são definidas pelos metadados da variante. Conferir
evidência do cenário, não interpretar versão do nome como compatibilidade.

[Investigação ativa](../../docs/investigations/cuphead-0.2.3/README.md) ·
[build](../../quasar/BUILDING.md).
