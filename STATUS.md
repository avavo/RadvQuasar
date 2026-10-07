# Quasar — status resumido

Atualizado em 2026-10-06. A autoridade de navegação vigente é
[docs/current-status.md](docs/current-status.md); a cronologia detalhada é
[PORT_STATUS.md](PORT_STATUS.md).

**Ativo: [perf-restored](packages/quasar940-adrenotools/perf-restored/README.md)**:
0001–0029 + 0033–0039. Desempenho recolocado por pedido explícito do usuário;
BCn/ASTC 0030–0032 e addons retirados, 0024/ID e 0039/nome preservados.
Replay 36/113 e build PASS; Cuphead título/tutorial limpos capturados, pacote
confirmado em maps, gameplay correto relatado. Rollback29 FAIL visual relatado.
FEX/contêiner inalterados; culpado entre 0030–0032 e validação ampla OPEN.

**Extensões: [extensions250 candidato](packages/quasar940-adrenotools/extensions250/README.md)**,
0040–0044 sobre perf-restored: 250 device extensions medidas no ICD direto,
227 pelo Wrapper. Sondas das 24 novas PASS na GPU (direto e Wrapper), 220/220
readbacks idênticos ao perf-restored, host141/141. Jogos NOT TESTED. Knob
`batch250` esconde as 24 novas.
[Evidência](data/devices/SM-S926B/2026-10-06-vulkan-extensions-250/RESULTS.md).

**Anterior: [extensions3 candidato](packages/quasar940-adrenotools/extensions3/README.md)**,
0040/0041/0042 sobre perf-restored. Três extensões acrescentadas, ICD226,
API1.4.363; barycentric GPU wrong=0/guards=0 e host128/128. Regressores
executados sem erro GPU novo; comparação dos arquivos/Wrapper final
INCOMPLETE pela queda ADB. Cuphead candidato NOT TESTED.
[Evidência](data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/RESULTS.md).
Linhas perf6/geom abaixo são resultados históricos, não o perfil ativo.

| Área | Estado |
| --- | --- |
| Série consolidada / perfil ativo | Consolidada 0001–0022; perf-restored = 0001–0029 + 0033–0039, replay 36/113 PASS. BCn/ASTC recentes ausentes |
| **Cuphead/perf6 → perf6-r2 / 0039** | Original e r2 TESTED / FAIL visual. Nome corrigido; BC3/core 16384 pixels errados→0 e 24 pares BC1–BC3 exatos Samsung, mas o jogo continua corrompido mesmo com BC3 nativo. Upload real em investigação; causa restante OPEN |
| **perf6 → perf6-r1 / 0038** | Concorrência, teardown e escopo ADPF corrigidos. Build, 25 contratos host e lifecycle C no S926B PASS (serviço simulado, GPU=0). Serviço real/jogos/FPS NOT TESTED; não declarar “sem bugs” |
| Compute próprio | Subconjunto PROVEN; limites fail-closed documentados |
| Graphics | RADV + ACO; base funcional, não conformidade geral |
| Hang no Cuphead/S926B | 0023 (proposto) segurou 6 min sem DEVICE_LOST no visual5, sem diag6; causa raiz do RELEASE_MEM perdido não isolada |
| Patch 0023 | Proposto; GTA SA/S721B e Cuphead/S926B validados |
| 0.2.3 Cuphead visual | **Resolvido no driver**: 0024 (proposto), driverID Samsung sob o Wrapper; Cuphead correto no Ludashi de fábrica |
| Pacote validado no Cuphead | v0.2.3 / visual5 = 0022 + 0023 + 0024; regressão 220/220, AHB 14/14 |
| **0.2.5 / geom8** | **geom7 + 0030/0031**; BCn 540/540, geometria 10/10. RDR2 testado pelo usuário: mesmo visual/FPS do lt2. Regressão antiga 219/220: única diferença é a prancha BC ampliada |
| **FPS / perf1 experimental** | Usuário reproduziu ERR_GFX_STATE: TESTED / FAIL. Causa OPEN; não promover modo 2. Default geom8 permanece modo 1 |
| **ASTC / 0032 experimental** | Arm host 2048 blocos, política 292/292; sampling UNORM 940 4/4 e transcode BC4/5/7 executado. Qualidade não aprovada; sRGB/combinações abertas. Sessão RDR2 não ativou ASTC e forçou BCn no Wrapper |
| Lt2 vs geom7 / benchmark atual | Relatos: lt2 > geom7, geom8≈lt2; logs salvos. Perfil contemporâneo/FPS final indisponível; causa OPEN |
| geom3 experimental | Mesmo ICD geom2 + companion BCn opt-in; estado compute 1260/1260, matriz final INCOMPLETE pela queda do ADB, jogos NOT TESTED. [Ativação](packages/quasar940-adrenotools/geom3/README.md) |
| Fechamento do 0025 | Dois streams e tess+GS grande corrigidos: alinhamento LDS de 8 bytes; 20/20 repetições por caso, sem erros novos GPU |
| API / extensões | Vulkan1.4.363 preservado; controle atual ICD223/Wrapper207, extensions2 225/209, extensions3 ICD226/Wrapper final INCOMPLETE; extensions250 ICD250/Wrapper227 medidos. Contagem UI226 não é a mesma rota |
| RDR2 Vulkan | Geom2–6 falharam; 0026 scratch, 0027 PWS, 0028 lifetime e 0029 sem prefetch incorporados no geom7. Diagnóstico equivalente rodou 18 min sem erro GPU; visual/FPS permanecem abertos. [0029](data/devices/SM-S926B/2026-10-05-rdr2-dispatch-26/RESULTS.md) |
| Limites restantes | Jogos/FPS, mesh/task, combinações não exercitadas e CTS não validados |
| RDR2 diag3 | Primeiro GTO + 65 blobs capturados; jogo FAIL por hang. Controle 920 old aborta por SCOption desconhecida; comparação INCOMPLETE, não fix. [Captura](data/devices/SM-S926B/2026-10-05-rdr2-diag3-capture-22/RESULTS.md) |
| visual1–4 | Instrumentos de diagnóstico da bisseção; substituídos pelo visual5 |
| CTS / estabilidade geral | Não concluídos |

Causa do glitch de 03/10: as bibliotecas então testadas decidem a emulação pelo driverID e, fora
do Samsung, emulam BC1–BC3 de um jeito que quebra o upload do DXVK 2.x. Pendentes para a
0.2.4: naquela versão BC4–BC7 ainda dependiam da camada antiga, e o alias
KHR dela causava page fault no stock. O geom8 corrige a emulação interna,
sem depender dessa camada; validação de jogo ainda pendente.
Em 06/10, outra camada, baseada em nome, trouxe a mesma classe de corrupção
ao Cuphead/perf6. [0039 e evidência](data/devices/SM-S926B/2026-10-06-cuphead-name-35/RESULTS.md)
complementam o 0024; não houve motivo para reverter os fixes nativos BCn/GPU.
[BCn atual](data/devices/SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md) ·
[desempenho](data/devices/SM-S926B/2026-10-05-performance-0031-29/RESULTS.md) ·
[ASTC e limites](data/devices/SM-S926B/2026-10-05-astc-port-31/RESULTS.md).

[Revisão perf6 e validação 0038](data/devices/SM-S926B/2026-10-06-perf6-audit-34/RESULTS.md) ·
[ASTC no aparelho](data/devices/SM-S926B/2026-10-05-astc-device-32/RESULTS.md).

[Investigação e limites](docs/investigations/cuphead-0.2.3/README.md) ·
[0025 e evidência](data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md) ·
[histórico deste arquivo](archive/documentation/status/STATUS-through-2026-10-02.md).

Wave32 de geometria é o default do geom2. `RADV_XCLIPSE_GE_WAVE64=1` serve
para A/B: pode restaurar o hang de GS comum e não é fallback seguro para jogos.
