# Predicados/VOP1 — captura intermediária

Este diretório preserva a primeira captura de `not`, compare e select feita em
2026-09-20. Ela provou as formas VOP1/VOPC/VCC no S926B e registrou a matriz
daquele ponto (`pass=14`). O shader `not` desta captura ainda combinava NOT
com outra ALU, por isso o word ACO mostrado em `aco-encodings.log` não é a
prova isolada final de `v_not_b32`.

A rodada final corrigiu o teste para NOT puro, acrescentou a correção de
binding esparso e TGID.x/multi-workgroup e repetiu regressões. A autoridade
vigente é:

[P5 compute closure](../2026-09-20-p5-final-01/RESULTS.md), com matriz
`pass=15 unsupported=0 fail=0` e logs diretos separados.

Os três logs deste diretório permanecem inalterados como evidência histórica;
não devem ser confundidos com a matriz final.
