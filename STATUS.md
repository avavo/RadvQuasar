# Quasar — status resumido

Atualizado em 2026-10-05. A autoridade de navegação vigente é
[docs/current-status.md](docs/current-status.md); a cronologia detalhada é
[PORT_STATUS.md](PORT_STATUS.md).

| Área | Estado |
| --- | --- |
| Série consolidada | 0001–0022; geom8 proposto chega ao 0031, replay 31/109 PASS |
| Compute próprio | Subconjunto PROVEN; limites fail-closed documentados |
| Graphics | RADV + ACO; base funcional, não conformidade geral |
| Hang no Cuphead/S926B | 0023 (proposto) segurou 6 min sem DEVICE_LOST no visual5, sem diag6; causa raiz do RELEASE_MEM perdido não isolada |
| Patch 0023 | Proposto; GTA SA/S721B e Cuphead/S926B validados |
| 0.2.3 Cuphead visual | **Resolvido no driver**: 0024 (proposto), driverID Samsung sob o Wrapper; Cuphead correto no Ludashi de fábrica |
| Pacote validado no Cuphead | v0.2.3 / visual5 = 0022 + 0023 + 0024; regressão 220/220, AHB 14/14 |
| **0.2.5 / geom8** | **geom7 + 0030/0031**; BCn 540/540, geometria 10/10. RDR2 testado pelo usuário: mesmo visual/FPS do lt2. Regressão antiga 219/220: única diferença é a prancha BC ampliada |
| **FPS / perf1 experimental** | Usuário reproduziu ERR_GFX_STATE: TESTED / FAIL. Causa OPEN; não promover modo 2. Default geom8 permanece modo 1 |
| **ASTC / 0032 experimental** | Port interno BC4/5 UNORM + BC7 2D compilado; Arm host 2048 blocos e políticas 292/292. Qualidade lossy, descriptor 940/GPU/FPS NOT TESTED. BC6H/SNORM mantêm fallback correto |
| Lt2 vs geom7 / benchmark atual | Relatos: lt2 > geom7, geom8≈lt2; logs salvos. Perfil contemporâneo/FPS final indisponível; causa OPEN |
| geom3 experimental | Mesmo ICD geom2 + companion BCn opt-in; estado compute 1260/1260, matriz final INCOMPLETE pela queda do ADB, jogos NOT TESTED. [Ativação](packages/quasar940-adrenotools/geom3/README.md) |
| Fechamento do 0025 | Dois streams e tess+GS grande corrigidos: alinhamento LDS de 8 bytes; 20/20 repetições por caso, sem erros novos GPU |
| API / extensões | Vulkan 1.4.363 no ICD e Wrapper; 227 OPEN: ICD 223, Wrapper Ludashi 209 |
| RDR2 Vulkan | Geom2–6 falharam; 0026 scratch, 0027 PWS, 0028 lifetime e 0029 sem prefetch incorporados no geom7. Diagnóstico equivalente rodou 18 min sem erro GPU; visual/FPS permanecem abertos. [0029](data/devices/SM-S926B/2026-10-05-rdr2-dispatch-26/RESULTS.md) |
| Limites restantes | Jogos/FPS, mesh/task, combinações não exercitadas e CTS não validados |
| RDR2 diag3 | Primeiro GTO + 65 blobs capturados; jogo FAIL por hang. Controle 920 old aborta por SCOption desconhecida; comparação INCOMPLETE, não fix. [Captura](data/devices/SM-S926B/2026-10-05-rdr2-diag3-capture-22/RESULTS.md) |
| visual1–4 | Instrumentos de diagnóstico da bisseção; substituídos pelo visual5 |
| CTS / estabilidade geral | Não concluídos |

Causa do glitch: a camada BCn e o Wrapper decidem a emulação só pelo driverID e, fora
do Samsung, emulam BC1–BC3 de um jeito que quebra o upload do DXVK 2.x. Pendentes para a
0.2.4: naquela versão BC4–BC7 ainda dependiam da camada antiga, e o alias
KHR dela causava page fault no stock. O geom8 corrige a emulação interna,
sem depender dessa camada; validação de jogo ainda pendente.
[BCn atual](data/devices/SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md) ·
[desempenho](data/devices/SM-S926B/2026-10-05-performance-0031-29/RESULTS.md) ·
[ASTC e limites](data/devices/SM-S926B/2026-10-05-astc-port-31/RESULTS.md).

[Investigação e limites](docs/investigations/cuphead-0.2.3/README.md) ·
[0025 e evidência](data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md) ·
[histórico deste arquivo](archive/documentation/status/STATUS-through-2026-10-02.md).

Wave32 de geometria é o default do geom2. `RADV_XCLIPSE_GE_WAVE64=1` serve
para A/B: pode restaurar o hang de GS comum e não é fallback seguro para jogos.
