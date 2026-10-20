# Auditorias publicadas

- [Continuação de 19/10 — r9](quasar-port-policy-r9-20261019/README.md): PM4, geometria, DCC/MSAA e macros sem uso; 4.981.600 pares host mais 33.600 controles. Dez janelas e 42 linhas curtas revistas permanecem. ADB indisponível.
- [Revisão ampliada de 19/10 — r8](quasar-port-policy-r8-20261019/README.md): duas integrações reescritas, 33.600 pares host e busca entre arquivos. Doze coincidências revistas permanecem; não certifica zero Jim. ADB indisponível nesta rodada.
- [r7 e seus limites](quasar-port-policy-r7-20261019/README.md): zero no comparador contextual original, sem certificar ausência de código derivado.

## Histórico da v0.3.1

- [Revisão atual dos resíduos](jimvulkan-residual-review-20261014/README.md): 206 coincidências em contexto, incluindo 117 linhas de código executável de compatibilidade. Não certifica zero JimVulkan nem autoria exclusiva.
- [Validação da v0.3.1](jimvulkan-residual-review-20261014/public/validation.json): fonte, reconstrução da biblioteca e registros de GPU conferidos.
- [Auditoria dos 11 commits do Jim](jimvulkan-11-commits-20261014/README.md): equivalências, candidatos e diferenças que exigem validação.
- [Revisão anterior v0.3.0](jimvulkan-replacement-20261014/README.md), [limpeza Minimal](jimvulkan-cleanup-20261014/README.md) e [substituição dos diagnósticos](quasar-owned-diagnostics-20261014/README.md): histórico de cada etapa e seus limites.
- [Entrega ao celular](../../docs/history/quasar-v031-delivery-20261014.md) e [plano de 15/10](../../docs/plans/2026-10-15-jim-bcn-mesa.md).

Os diretórios `public/` contêm derivadas dos registros originais. `_publication.original_sha256` identifica o original local; `publication.json` registra também o hash da derivada. Identificadores do aparelho e caminhos da máquina foram substituídos; strings de gpuinfo são reduzidas aos contadores de falha quando aplicável. Referências de hash dentro dos registros continuam descrevendo os originais, salvo indicação explícita em contrário.

Logs brutos, readbacks binários e bibliotecas reconstruídas não são publicados. `public/log-index.json` preserva nomes relativos, tamanhos e hashes dos logs locais, sem seu conteúdo. Os verificadores de evidência local continuam exigindo os registros brutos produzidos pelas sondas; uma derivada pública não substitui esse arquivo. Os testes host e scripts de build permitem repetir a coleta em outro ambiente.

`quasar/scripts/publish-owned-evidence.py` gera as derivadas sem alterar JSONs originais. Os JSONs/patches do GitHub preservados na auditoria dos 11 commits são fontes públicas do repositório de referência, com seus avisos de autoria e licenças preservados. A série de fonte do driver permanece fixada no perfil; a migração para fonte Mesa diretamente versionado está planejada para a próxima sessão.
