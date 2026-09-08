# NIR +66 — forma literal do emitter validada

Mesmo binário/recursos/API dos testes +1/+2; única alteração experimental:
SPIR-V com literal 66. Oito casos passaram (NIR e legado), incluindo
`ffffffff + 66 = 00000041`, controles sem dispatch, guards e fences.
CS/WAIT raw=0 errno=0; consultas de contexto sem indicação de faults/resets.
Logcat antes/depois coletado com sucesso e sem matches de falhas GPU;
dmesg negado, preservado com exitCode=1. Não atribuir ausência global de
faults a um log kernel inacessível.

[Relatório integrado, comandos e limites](../2026-09-08-nir-gpu-01/RESULTS.md).
