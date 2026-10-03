# Quasar — estado e marcos do port

Atualizado em 2026-10-03. Este arquivo é a entrada dos marcos, não outra
pilha de relatos “atuais”. Resumo vigente em [docs/current-status](docs/current-status.md).
Todas as entradas acumuladas foram preservadas na
[cronologia integral arquivada](archive/documentation/timeline/PORT_STATUS-through-2026-10-03.md).

## Trabalho vigente

**0.2.3 (Cuphead visual): causa PROVEN e corrigido no driver.** A camada BCn e o Wrapper
dos launchers Winlator escolhem a emulação BCn só pelo driverID. Para todo driver que não é
o Samsung, emulam BC1–BC3, e essa emulação quebra o upload do DXVK 2.x
(`vkCmdCopyBufferToImage2`): blocos BC3 crus apareciam como RGBA8. O 0024 faz o 940
reportar o driverID Samsung sob o Wrapper; BC1–BC3 ficam nativos, idênticos ao stock bit a
bit. O visual5 (0022 + 0023 + 0024) corrige o Cuphead no Ludashi de fábrica e jogou 6 min
sem DEVICE_LOST. Regressão 220/220. 0023 e 0024 continuam propostos até serem numerados na
série. [Resultados](data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md) ·
[investigação](docs/investigations/cuphead-0.2.3/README.md).

## Marcos de continuidade

| Marco | Evidência e limite |
| --- | --- |
| Compute/P5 fechado no subconjunto | [Matriz](quasar/docs/compute-matrix.md), [P5 final](data/devices/SM-S926B/2026-09-20-p5-final-01/RESULTS.md) |
| Graphics funcional | [Resumo de provas](quasar/docs/graphics-evidence.md), sem CTS/global PASS |
| 0016 / confirmação S926B | [220/220 Quasar; 210/220 stock](data/devices/SM-S926B/2026-10-01-p71b-confirm-01/RESULTS.md) |
| 0017 / política p71e | [Memória/API/GPU](data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md) |
| 0018 / import GPU VA32 | [Heap importado](data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md) |
| 0019 / descriptor pool | [Fix CPU BCn e regressões](data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md) |
| 0020 / VOPD | [Compute corrigido](data/devices/SM-S926B/2026-10-02-vopd-fix-09/RESULTS.md) |
| 0021 / delay ALU | [Guard ACO e visual persistente](data/devices/SM-S926B/2026-10-02-visual-delay-10/RESULTS.md) |
| 0022 / prolog | [Fix nativo; Cuphead puro FAIL](data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md) |
| Diag6 / S926B | [Progresso de jogo nas janelas, não fix isolado](data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md) |
| 0023 recebido / S721B | [Proposta/workaround](quasar/radv-integration/mesa-26.3-devel/fix-hang-940-20261003/README.md); Cuphead/S926B: 6 min sem DEVICE_LOST no visual5 |
| 0024 / driverID sob o Wrapper | [Proposta](quasar/radv-integration/mesa-26.3-devel/wrapper-driver-id-20261003/README.md); [Cuphead correto no Ludashi de fábrica](data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md) |

A série consolidada permanece **0001–0022**. 0023 (hang) e 0024 (driverID) são propostos
e vão juntos no pacote visual5; numerá-los na série é decisão do mantenedor.

[Reorganização da árvore](docs/repository-layout.md) ·
[auditoria](docs/maintenance/2026-10-03-repository-audit.md).
Nesta rodada não houve jogo/probe GPU ou mudança de configurações no telefone.
