# Quasar — estado e marcos do port

Atualizado em 2026-10-04. Este arquivo é a entrada dos marcos, não outra
pilha de relatos “atuais”. Resumo vigente em [docs/current-status](docs/current-status.md).
Todas as entradas acumuladas foram preservadas na
[cronologia integral arquivada](archive/documentation/timeline/PORT_STATUS-through-2026-10-03.md).

## Trabalho vigente

**0.2.5 / geom2: sondas de geometria fechadas, jogos locais NOT TESTED nesta rodada.** O 0025
proposto soma ao visual5 NGG/streamout e queries compatíveis com o geometry
engine do 940, ponteiros HS/GS corretos e wave32. Sondas DXVK 9/9; geometria
10/10, sem novos erros nos contadores completos; regressão 220/220 contra
Quasar 0019. Dois streams e tess+GS grande corrigidos por alinhamento LDS
de 8 bytes, preservando wave32; 20 repetições de cada caso passaram.
Vulkan 1.4.363 no ICD e Wrapper; 227 extensões OPEN (223/209 medidos).
Mesh/task, FPS e jogos não validados.
`RADV_XCLIPSE_GE_WAVE64=1` é diagnóstico e pode reintroduzir hang de GS.
[0025](quasar/radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md) ·
[resultados](data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md) ·
[pacote](packages/quasar940-adrenotools/geom2/README.md).

**BC1–BC3, prioridade da revisão:** **120/120 pares nativos exatos contra
Samsung com a camada original do Ludashi**, após retomada do ADB.
BC1 RGB/RGBA, BC2/BC3 UNORM/sRGB, 5 variantes, 3 APIs; guards intactos,
sem incremento nos contadores GPU completos. Produção e 0024
preservados, nenhum patch BC1–BC3 especulativo; candidato de hardening da
camada separado e não instalado. [Resultados/limites](data/devices/SM-S926B/2026-10-04-bcn-native-closure-18/RESULTS.md) ·
[candidato experimental](packages/bcn-layer/EXPERIMENTAL.md).

**Geom3 criado, experimental opt-in:** mesmo ICD geom2, companion BCn com o
0002 extra BC4–BC7. Não troca a camada original; importar o ZIP não basta para
ativá-lo. Fixture revisado de estado compute **1260/1260**, CPU staging **7/7**.
Matriz final INCOMPLETE pela queda do ADB: BC4–BC7 finais NOT PROVEN, jogos/
220 com a camada NOT TESTED. ZIP no Downloads PC, transferência ao telefone
pendente. [Guia](packages/quasar940-adrenotools/geom3/README.md) ·
[provas/limites](data/devices/SM-S926B/2026-10-04-geom3-bcn-19/RESULTS.md).

## Milestone anterior concluída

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
| 0025 / geometria NGG do 940 | [Fechamento geom2](data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md); 9/9 DXVK, 10/10 geometria, 220/220 Quasar; jogos locais NOT TESTED nesta rodada |
| RDR2 / Vulkan | `ERR_GFX_STATE` externo em geom1/geom2, FAIL relatado / causa OPEN. [Caminho esperado e revisão GFX](docs/investigations/rdr2-vulkan/README.md); teste local posterior |

A série consolidada permanece **0001–0022**. 0023 (hang) e 0024 (driverID) são propostos
e vão juntos no pacote visual5. O geom2 acrescenta o proposto 0025 revisado, sem mudar
a lista padrão do verificador; integrar essas propostas na série é decisão
separada de registrar o código no Git.

[Reorganização da árvore](docs/repository-layout.md) ·
[auditoria](docs/maintenance/2026-10-03-repository-audit.md).
A rodada geom2 executou sondas e regressões nativas. Nenhum jogo nem
configuração de launcher foi alterado; geom2 foi apenas entregue no Download.
