# Compatibilidade DXVK — matriz de continuidade

Atualizado em 2026-10-03. Série consolidada 0001–0022. Narrativas e matrizes
datadas da auditoria P7.2 permanecem no
[histórico](../../archive/documentation/module/dxvk-compatibility-through-2026-10-02.md).
Não interpretá-las como estado posterior aos fixes0020/0022.

## Separar os caminhos

ICD nativo, RADV+ACO, backend próprio compute e Wrapper têm capacidades e
contratos distintos. O Wrapper pode fornecer apresentação/BCn que o ICD
nativo não fornece diretamente. Versão de DXVK/feature anunciada não prova
execução correta de todos os shaders ou estabilidade do jogo.

| Área | Estado delimitado |
| --- | --- |
| Texturas/RT/depth/blending/MSAA/draws | Subconjunto Level1 funcional; [210/220 stock](graphics-evidence.md), não todos os formatos/combinações |
| Robust/null buffers, offsets dinâmicos, array SSBO não uniforme | Casos ACO da [auditoria P7.2](../../data/devices/SM-S926B/2026-10-01-p72-dxvk-audit-01/RESULTS.md) passaram |
| Robust/null image/texel em wave32 | Casos anteriores FAIL corrigidos por [VOPD0020](../../data/devices/SM-S926B/2026-10-02-vopd-fix-09/RESULTS.md) |
| Vertex prolog/GPL/dynamic input | Casos nativos específicos corrigidos por [0022](../../data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md); não valida todo GPL/EDS |
| Descriptor buffers/imports | Cobertura do [probe0018](../../data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md), não prova completa de descriptor indexing/update-after-bind |
| Transform feedback | FAIL de execução; controle stock passa, não revalidado como corrigido |
| GS/tessellation/geometry streams | Não comprovados integralmente nos controles citados |
| WSI Android nativo/BCn completo | Sem aprovação geral; caminhos Wrapper são distintos |
| synchronization2/timeline/BDA/atomics gerais | Não promovidos a PASS por testes que não os exercitam |
| Estabilidade/FPS/CTS globais | OPEN |

## Cuphead 0.2.3

Somente o Cuphead está no trabalho ativo. A sessão recente relatou Quasar
visual correto com DXVK1.10.3, e stock correto versus Quasar corrompido no
mesmo DXVK2.3. Stock não inicializou o 2.7.1 naquele controle por maintenance5;
isso não era um A/B positivo na mesma versão.

Sem descriptor buffer, GPL desligado, DCC desligado e ACO conservador não
resolveram nos testes reportados. Igualar as opções do Wrapper também não
resolveu pelo usuário. Essas observações não provam que toda uma categoria
do driver esteja correta. Não culpar apenas configurações.

[Detalhe, evidência e hipóteses](../../docs/investigations/cuphead-0.2.3/README.md).
visual1 pronto como diagnóstico, sem bisseção/causa/correção registradas.

## Hang separado

Diag6 permitiu progresso em janelas registradas, mas muda sincronização/timing.
0023 recebido é workaround validado pelo colaborador em GTA SA/S721B;
Cuphead/S926B NOT TESTED. Não transformar isso em compatibilidade universal
ou conclusão da milestone visual.
[Evidência0023](../../data/devices/SM-S721B/2026-10-03-gtasa-hang/RESULTS.md).
