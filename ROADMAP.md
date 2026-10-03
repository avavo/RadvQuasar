# Roadmap Quasar

Atualizado em 2026-10-03. Estado vigente em
[docs/current-status.md](docs/current-status.md). Escopo de cada milestone
não se amplia por resultados recebidos de outros jogos.

| Marco | Estado | Limite / próximo critério |
| --- | --- | --- |
| P5 / P5.2 compute | Fechado no subconjunto | Limites e fail-closed na matriz compute |
| P6 primeiro triângulo | Comprovado no 940 | História de contexto/register layout preservada |
| P7 base gráfica e aplicações | Funcional no subconjunto | Jogos/CTS não recebem PASS global |
| 0001–0022 | Série consolidada | Fixes/reprodução/evidência nativa versionados |
| 0023 hang recebido | Proposta/workaround | Cuphead/S926B ainda não validados |
| **0.2.3 Cuphead visual** | **OPEN; trabalho ativo** | Causa causalmente identificada, menor correção correta, cenários e regressões PASS |
| 0.2.4 problemas compartilhados | Futuro | Classes comuns registradas sem expandir 0.2.3 |
| CTS e estabilidade geral | Em aberto | Validação por recursos/cenários, não inferida de screenshots |

## 0.2.3 — sequência de saída

1. Instrumentar apenas o que ajude a localizar a corrupção do Cuphead.
2. Isolar draw/shader/recurso/estado com menor A/B, sem presumir a causa.
3. Confirmar com evidência adicional e um reproducer quando possível.
4. Implementar a menor correção correta; draw skip não é uma solução.
5. Validar menu, loading, gameplay, transições, efeitos, HUD, personagens,
   background e partículas, com regressões pertinentes ao caminho alterado.
6. Registrar causa, evidência, arquivos, testes e limites. Se não houver causa
   determinada, manter OPEN; não inventar solução.

[Investigação recente](docs/investigations/cuphead-0.2.3/README.md) ·
[matriz compute](quasar/docs/compute-matrix.md) ·
[roadmap histórico](archive/documentation/roadmaps/roadmap-through-2026-10-01.md).
