# NIR +2 — execução passou; falha de transporte pós-teste preservada

Oito casos passaram: NIR e legado, duas entradas, wrap `ffffffff + 2 = 1`
e controle sem dispatch. Todos com fence=1, CS/WAIT raw=0 errno=0, guards
intactos e consultas de contexto sem faults/resets. `run.json` exitCode=0.

Após o cliente terminar, o usuário desconectou o cabo acidentalmente (confirmou
na conversa). `logcat-after.json` exitCode=255; dmesg/uptime subsequentes
falharam por dispositivo ausente. Preservados sem sobrescrita.
Coletas `recovery-*` após reconexão recuperaram logcat/uptime: uptime crescente
de 124087.83 para 124121.58 s, sem reboot observado. dmesg segue negado.
Não houve re-submit nesta recuperação.

[Relatório integrado, comandos e limites](../2026-09-08-nir-gpu-01/RESULTS.md).
