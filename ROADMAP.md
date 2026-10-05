# Roadmap Quasar

Atualizado em 2026-10-04. Estado vigente em
[docs/current-status.md](docs/current-status.md). Escopo de cada milestone
não se amplia por resultados recebidos de outros jogos.

| Marco | Estado | Limite / próximo critério |
| --- | --- | --- |
| P5 / P5.2 compute | Fechado no subconjunto | Limites e fail-closed na matriz compute |
| P6 primeiro triângulo | Comprovado no 940 | História de contexto/register layout preservada |
| P7 base gráfica e aplicações | Funcional no subconjunto | Jogos/CTS não recebem PASS global |
| 0001–0022 | Série consolidada | Fixes/reprodução/evidência nativa versionados |
| 0023 hang | Proposto; GTA SA/S721B e Cuphead/S926B validados | Numerar na série; medir o custo de FPS |
| **0.2.3 Cuphead visual** | **Resolvido no driver (0024, visual5)** | Numerar 0024 na série |
| 0.2.4 problemas compartilhados | Coberto pela 0.2.3 (relato do usuário: os jogos previstos funcionaram com o ID Samsung) | BC4–BC7 e alias KHR seguem como defeitos da camada BCn dos launchers |
| **0.2.5 compatibilidade ampliada** | **Geometria: geom2 / 0025 revisado** | Sondas DXVK 9/9, geometria 10/10, 220/220 Quasar 0019. Dois casos pendentes corrigidos com alinhamento LDS; jogos locais NOT TESTED nesta rodada. Vulkan 1.4 medido, 227 extensões OPEN (223/209). [Resultados](data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md) |
| geom3 / BCn extra | Experimental opt-in, sem promoção | ICD geom2 + companion 0002; estado compute 1260/1260, CPU staging 7/7; matriz final interrompida pelo ADB. [Ativação/limites](packages/quasar940-adrenotools/geom3/README.md) |
| CTS e estabilidade geral | Em aberto | Validação por recursos/cenários, não inferida de screenshots |

## 0.2.5 — próximos critérios

1. Validar geom2 em jogos, incluindo rechecagem de Cuphead/GTA e DXVK 1.10.x;
   registrar cenário e desempenho, sem transferir o PASS do visual5.
2. Dois limites de geometria fechados com sondas e controle stock. Resolver
   o contrato de 227 extensões com lista nominal e compatibilidade do Wrapper,
   sem anunciar suporte fictício ou inferir CTS da API reportada.
3. Manter a regressão 220/220 Quasar; ampliar a matriz conforme novos caminhos
   forem exercitados. Não inferir DX12/Vulkan geral, mesh/task ou CTS destes testes.
4. RDR2/Vulkan: FAIL relatado externamente em geom1/geom2, causa OPEN.
   [Auditoria estática](docs/investigations/rdr2-vulkan/README.md) concluída;
   capturar o primeiro erro no teste local quando o jogo estiver instalado.
5. BC1–BC3: [120 pares nativos exatos](data/devices/SM-S926B/2026-10-04-bcn-native-closure-18/RESULTS.md)
   com camada original; controle concluído, sem patch novo. Filtering/arrays/
   streaming e demais caminhos não recebem PASS destes testes.
   O hardening BCn amplo é candidato separado, não altera a produção.
6. Geom3: reconectar o ADB, recuperar capturas e executar matriz final nova
   com Samsung pareado antes de testar jogos. Transfer-src/readback comprimido
   continua fail-closed; não remover restrições para fingir compatibilidade.
   Seleção do ZIP não ativa a camada automaticamente; manter a original intacta.

`RADV_XCLIPSE_GE_WAVE64=1` é A/B, não recomendação de uso: pode restaurar o hang
de GS comum. A milestone não está concluída.

## 0.2.3 — sequência de saída (concluída em 2026-10-03)

Todos os passos abaixo foram cumpridos:
[causa, evidência, correção e testes](data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).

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
