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

- **0.2.5 — geometria/compatibilidade:** [0025](../../quasar/radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md),
  [sondas e limites](../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md).
  Geom2: 9/9 DXVK, 10/10 geometria, 220/220 Quasar; jogos locais não testados nesta rodada.
- [RDR2 / Vulkan — auditoria estática](rdr2-vulkan/README.md): FAIL externo
  relatado em geom1 e geom2, causa OPEN. Caminho GFX e bugs anteriores cruzados;
  sem execução local, sem patch especulativo, teste local posterior.
- 0.2.4: o [roadmap](../../ROADMAP.md) registra relato positivo dos jogos
  previstos com o ID Samsung. BC4–BC7 e o alias KHR da camada BCn antiga
  continuam limites técnicos, não foram corrigidos pelo 0025.

## Contexto anterior / referências

- [Diag6 e avanço de estabilidade](../../archive/documentation/investigations/diag6-hang-recovery.md).
- [Memória/sync e evidências negativas](../../archive/documentation/investigations/memory-sync-investigation.md).
- [Comparação JimVulkan](../references/jimvulkan-xclipse-comparison.md).
- [Portabilidade 530/920](../references/xclipse-530-920-portability-map.md).
- [Workaround 0023](../../quasar/radv-integration/mesa-26.3-devel/fix-hang-940-20261003/README.md), validado também no Cuphead/S926B com o visual5.

Esses temas não expandem automaticamente a milestone Cuphead. A entrada
vigente é [current-status](../current-status.md), não cada relatório antigo.
