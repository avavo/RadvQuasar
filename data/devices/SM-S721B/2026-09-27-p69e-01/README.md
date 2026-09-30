# P6.9e — dados brutos da investigação (SM-S721B, 2026-09-27)

Conclusões e classificação em [`../2026-09-27-p69f-01/RESULTS.md`](../2026-09-27-p69f-01/RESULTS.md).

| Pasta em `raw/` | Conteúdo |
| --- | --- |
| `colorcap-142748/` | captura IB + BOs (interposer) do `gradient.frag`, stock e Quasar |
| `p69e-colorexp-*` | sonda de bits do EXP com gradiente e vermelho |
| `p69e-const4-*`, `p69e-sweep-*` | `const4.frag` (0.25/0.5/0.75/1.0) e varredura de bits |
| `p69e-c32-*`, `p69e-c32v-*` | knob `RADV_XCLIPSE_COLOR32` 1/2 × máscaras; comparação integral com stock |

`gradient-state-diff.txt`: saída de `quasar/scripts/pm4-state-diff.py` (estado final por
endereço físico, stock vs Quasar, e o código do PS dos dois).
