# Investigações

Investigações são separadas por objetivo e mantêm hipóteses, A/B, resultados
e limites junto dos links para evidência. Código/patches continuam no módulo;
logs e resultados permanecem por dispositivo/sessão.

## Concluída

- [0.2.3 — corrupção visual do Cuphead](cuphead-0.2.3/README.md): **resolvida no
  driver**. A causa era a emulação BCn da camada e do Wrapper dos launchers, escolhida
  pelo driverID; a correção é o 0024 com o pacote visual5.
  [Resultados](../../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).

- **BC1–BC3, subconjunto nativo revisado:** [120 pares exatos contra Samsung](../../data/devices/SM-S926B/2026-10-04-bcn-native-closure-18/RESULTS.md)
  com camada original do Ludashi; controle concluído sem novo patch nativo.
  Não é CTS, prova do RDR2 ou validação de todos os caminhos BCn.
  [Hardening extra da camada](../../packages/bcn-layer/EXPERIMENTAL.md) não promovido.

## Ativa

- **BCn → ASTC experimental:** [0032](../../quasar/radv-integration/mesa-26.3-devel/bcn-astc-20261005/README.md),
  [pesquisa Lee/GameNative/Winlator Mali](../references/bcn-astc-transcode.md).
  Host adaptado/compilado; qualidade adversarial não aprovada e hardware/FPS NOT TESTED.

- **BCn geom8 / FPS:** [0030/0031](../../quasar/radv-integration/mesa-26.3-devel/bcn-decode-20261005/README.md),
  [540 casos BCn](../../data/devices/SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md),
  [medições de desempenho e perf1](../../data/devices/SM-S926B/2026-10-05-performance-0031-29/RESULTS.md).
  Formatos internos corrigidos nas sondas; usuário relata geom8≈lt2 e perf1 FAIL.
  Causa do erro e perfil de FPS contemporâneo OPEN.

- **0.2.5 — geometria/compatibilidade:** [0025](../../quasar/radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md),
  [sondas e limites](../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md).
  Geom2: 9/9 DXVK, 10/10 geometria, 220/220 Quasar; jogos locais não testados nesta rodada.
- **RDR2 desempenho / perf2 (2026-10-06):** [mapa de desempenho e otimizações](rdr2-vulkan/performance-map-20261006.md):
  0033 ADPF (driver informa orçamento de quadro e threads críticas ao Android), FEX 2609 + DiskCache,
  `vk-alu-bench` para regras de ISA. Compilado; não testado no aparelho.
- **RDR2 geom8 × perf1 (logs):** [queda do geom8 = áudio do launcher; erro do perf1 sem contador SGPU; candidatos de FPS](../../data/devices/SM-S926B/2026-10-05-rdr2-benchmark-geom8-perf1-30/RESULTS.md).
- [RDR2 / Vulkan — capturas e correções](rdr2-vulkan/README.md): falhas locais
  em geom2–6; 0026–0029 isolados, diagnóstico equivalente ao geom7 rodou 18 min
  sem erro GPU. Visual/FPS continuam em investigação, CTS não inferido.
- 0.2.4: o [roadmap](../../ROADMAP.md) registra relato positivo dos jogos
  previstos com o ID Samsung. BC4–BC7 e o alias KHR da camada BCn antiga
  eram limites técnicos do 0025; a emulação interna BC4–BC7 foi corrigida no
  0030. A camada externa não recebe PASS por transferência.

## Contexto anterior / referências

- [Diag6 e avanço de estabilidade](../../archive/documentation/investigations/diag6-hang-recovery.md).
- [Memória/sync e evidências negativas](../../archive/documentation/investigations/memory-sync-investigation.md).
- [Comparação JimVulkan](../references/jimvulkan-xclipse-comparison.md).
- [Portabilidade 530/920](../references/xclipse-530-920-portability-map.md).
- [Workaround 0023](../../quasar/radv-integration/mesa-26.3-devel/fix-hang-940-20261003/README.md), validado também no Cuphead/S926B com o visual5.

Esses temas não expandem automaticamente a milestone Cuphead. A entrada
vigente é [current-status](../current-status.md), não cada relatório antigo.
