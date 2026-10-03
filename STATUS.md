# Quasar — status resumido

Atualizado em 2026-10-03. A autoridade de navegação vigente é
[docs/current-status.md](docs/current-status.md); a cronologia detalhada é
[PORT_STATUS.md](PORT_STATUS.md).

| Área | Estado |
| --- | --- |
| Série consolidada | 0001–0022; regressão gráfica 220/220 Quasar e 210/220 stock |
| Compute próprio | Subconjunto PROVEN; limites fail-closed documentados |
| Graphics | RADV + ACO; base funcional, não conformidade geral |
| Hang no Cuphead/S926B | Diag6 contorna nas janelas registradas; causa raiz não isolada |
| Patch 0023 recebido | Proposto; GTA SA/S721B validado pelo colaborador, Cuphead/S926B NOT TESTED |
| 0.2.3 Cuphead visual | OPEN; controles específicos negativos, sem correção comprovada |
| visual1 | Compilado/ZIP existente; bisseção no Cuphead NOT TESTED no registro |
| CTS / estabilidade geral | Não concluídos |

Igualar configurações do Wrapper no Ludashi não resolveu o artefato pelo
relato do usuário. O controle recente stock × Quasar com DXVK 2.3 separa
o problema de descriptor buffer como causa necessária; não declara todos
os descriptors, GPL, ACO ou layouts corretos.

[Investigação e limites](docs/investigations/cuphead-0.2.3/README.md) ·
[histórico deste arquivo](archive/documentation/status/STATUS-through-2026-10-02.md).
