# Investigações

Investigações são separadas por objetivo e mantêm hipóteses, A/B, resultados
e limites junto dos links para evidência. Código/patches continuam no módulo;
logs e resultados permanecem por dispositivo/sessão.

## Concluída

- [0.2.3 — corrupção visual do Cuphead](cuphead-0.2.3/README.md): **resolvida no
  driver**. A causa era a emulação BCn da camada e do Wrapper dos launchers, escolhida
  pelo driverID; a correção é o 0024 com o pacote visual5.
  [Resultados](../../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).

## Próxima

- 0.2.4: classes compartilhadas registradas na 0.2.3. BC4–BC7 e o alias KHR na camada
  BCn dos launchers; validar o ID Samsung sob o Wrapper em outros jogos.

## Contexto anterior / referências

- [Diag6 e avanço de estabilidade](../../archive/documentation/investigations/diag6-hang-recovery.md).
- [Memória/sync e evidências negativas](../../archive/documentation/investigations/memory-sync-investigation.md).
- [Comparação JimVulkan](../references/jimvulkan-xclipse-comparison.md).
- [Portabilidade 530/920](../references/xclipse-530-920-portability-map.md).
- [Workaround 0023](../../quasar/radv-integration/mesa-26.3-devel/fix-hang-940-20261003/README.md), validado também no Cuphead/S926B com o visual5.

Esses temas não expandem automaticamente a milestone Cuphead. A entrada
vigente é [current-status](../current-status.md), não cada relatório antigo.
