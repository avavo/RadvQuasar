# SSBO +2 e wrap

Referência Samsung: input13579bdf ->13579be1; inputffffffff ->1.
Push complementar, fence Vulkan e guards passaram. Primeiro submit capturado;
wrap sem interposer. Único delta nativo comparado ao +1: DWORD em0x28,
4a000081 ->4a000082. Não é execução do emitter/NIR próprio.

[Relatório completo, proveniência, comandos e bloqueio](../2026-09-08-ssboread-reference-01/RESULTS.md).
