# Quasar — status resumido

Atualizado em 2026-10-03. A autoridade de navegação vigente é
[docs/current-status.md](docs/current-status.md); a cronologia detalhada é
[PORT_STATUS.md](PORT_STATUS.md).

| Área | Estado |
| --- | --- |
| Série consolidada | 0001–0022; regressão gráfica 220/220 Quasar e 210/220 stock |
| Compute próprio | Subconjunto PROVEN; limites fail-closed documentados |
| Graphics | RADV + ACO; base funcional, não conformidade geral |
| Hang no Cuphead/S926B | 0023 (proposto) segurou 6 min sem DEVICE_LOST no visual5, sem diag6; causa raiz do RELEASE_MEM perdido não isolada |
| Patch 0023 | Proposto; GTA SA/S721B e Cuphead/S926B validados |
| 0.2.3 Cuphead visual | **Resolvido no driver**: 0024 (proposto), driverID Samsung sob o Wrapper; Cuphead correto no Ludashi de fábrica |
| Pacote atual | v0.2.3 / visual5 = 0022 + 0023 + 0024; regressão 220/220, AHB 14/14 |
| visual1–4 | Instrumentos de diagnóstico da bisseção; substituídos pelo visual5 |
| CTS / estabilidade geral | Não concluídos |

Causa do glitch: a camada BCn e o Wrapper decidem a emulação só pelo driverID e, fora
do Samsung, emulam BC1–BC3 de um jeito que quebra o upload do DXVK 2.x. Pendentes para a
0.2.4: BC4–BC7 seguem emulados pela camada antiga, com o mesmo defeito do stock, e o alias
KHR dela causa page fault no stock. [Resultados](data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).

[Investigação e limites](docs/investigations/cuphead-0.2.3/README.md) ·
[histórico deste arquivo](archive/documentation/status/STATUS-through-2026-10-02.md).
