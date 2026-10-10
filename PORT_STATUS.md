# Quasar — estado e marcos do port

Atualizado em 2026-10-09. Este arquivo é a entrada dos marcos, não outra
pilha de relatos “atuais”. Resumo vigente em [docs/current-status](docs/current-status.md).
Todas as entradas acumuladas foram preservadas na
[cronologia integral arquivada](archive/documentation/timeline/PORT_STATUS-through-2026-10-03.md).

## Trabalho vigente

**RE2 DX11, 2026-10-09:** `createShaderResourceView failed` (BC7). O Wrapper do
Winlator anuncia BC4–BC7 só na consulta legada; o DXVK lê só `VkFormatProperties3`.
O **0045** (pacote **extensions250-r1**) espelha essa resposta no ICD, e o jogo abre.
As texturas BC4–BC7 seguem erradas por causa da camada BCn antiga do Winlator
vanilla (sem `copy2`, sRGB→UNORM), e o Android matou o Winlator por RAM. O 940
não lê BC4–BC7 nativamente (medido). A camada **0003** corrige nas sondas, mas não
foi instalada. [Resultados](data/devices/SM-S926B/2026-10-09-re2-bc7-srv-38/RESULTS.md).

**250 extensões, 2026-10-06:** candidato **extensions250** = perf-restored +
0040–0044. 0043 (memória/descriptors, 3) e 0044 (21) levam o ICD direto de
226 a **250** device extensions pela contagem do fonte. Rascunho da sessão
anterior não compilava; corrigido, NV_raw_access_chains retirada (DXVK a usa
em todo SSBO D3D11), partitioned reescrito como waterfall, modo incremental
SEC implementado. Replay41/121, build Android, host141/141 PASS. No S926B:
ICD **250** medido, Wrapper 227 (17 das 24 passam), sonda nova PASS na GPU
direto e pelo Wrapper, 220/220 readbacks iguais ao perf-restored. ZIP em
Downloads do PC. Jogos NOT TESTED; `batch250` esconde o lote. Bloodborne no
Bachata-S4 com extensions2 não abre (relato): causa OPEN, app não está no S926B.
[Resultados](data/devices/SM-S926B/2026-10-06-vulkan-extensions-250/RESULTS.md).

**Extensões úteis, 2026-10-06:** candidato separado **extensions3** =
perf-restored + 0040 debug-marker + 0041 pipeline-properties + 0042 alias NV
barycentric. Replay39/114 e build PASS; ICD223→226, API1.4.363 e demais
campos anteriores preservados. CPU/API0040/0041 provados no extensions2,
direto/Wrapper. Barycentric final: quatro rotas diretas, quatro modos,
wrong=0/guards=0/counters iguais. 57 cenas por build: 52 DONE/cinco SKIP iguais;
comparação dos readbacks e Wrapper final interrompidos pela queda do ADB.
Host128/128 PASS. ZIP no PC, não selecionado nem enviado ao celular nesta
etapa; Cuphead candidato NOT TESTED. Perf-restored continua ativo. O pedido
de +20 dessa etapa foi depois superado pelo extensions250. [Resultados](data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/RESULTS.md)
· [triagem de 20](quasar/docs/vulkan-extension-expansion.md).

**Desempenho recolocado, pedido posterior em 06/10:** perfil ativo
[perf-restored](packages/quasar940-adrenotools/perf-restored/README.md) =
0001–0029 + 0033–0039, sem 0030–0032/BCn/ASTC ou addons upload/draw.
0033–0038 restauram desempenho/lifecycle; 0024/ID e 0039/nome preservados.
Replay 36/113 e build Android 163/163 PASS, ZIP entregue PC/celular com hash
conferido. Cuphead título/tutorial limpos em captura e maps confirma o pacote;
usuário confirmou gameplay correto. Culpado individual entre 0030–0032 e
validação ampla OPEN; não há benchmark de FPS nesta execução.
FEX/Wine/contêiner não alterados. O rollback abaixo é histórico, não o perfil atual.

**Rollback solicitado, 2026-10-06:** perfil ativo passa a **0001–0029**
(geom7), sem 0030–0039 nem addons upload/draw. Retiradas mudanças recentes
ASTC/BCn, desempenho, CPU/GPU, compilador, memória e ADPF. Mantidos fixes
0020–0029 de estabilidade/geometria/interop anteriores; FEX/contêiner não
alterados. Fonte conferida contra replay **29 patches / 109 arquivos PASS**.
Rebuild não equivale a fix comprovado. Após entrega, usuário relata
**Cuphead FAIL visual**, retornando ao aspecto de antes da identificação.
0024/driverID permanece no código; 0039/nome Xclipse saiu da build.
Isso reabre a falha por nome comprovada na camada instalada, sem demonstrar
que toda a corrupção restante tenha essa única causa. FPS não medido.
[Perfil/pacote](packages/quasar940-adrenotools/rollback29/README.md).

## Investigação recente interrompida — evidência preservada

**Cuphead / 0039 / perf6-r2, 2026-10-06:** perf6 original reproduziu o visual
antigo no Winlator vanilla. ID Samsung forçado confirmado no log, sem resolver.
A camada instalada é diferente da do Ludashi: decide BC1–BC3 pelo substring
Xclipse no nome e não intercepta CopyBufferToImage2. Nome Quasar MAGELLAN era
rejeitado. 0039 preserva 0024 e acrescenta Xclipse 940 ao nome, só nesse modelo.
A/B GPU r1→r2 (única mudança nome): BC3/core wrong=16384→0; 24 pares
BC1–BC3 exatos Samsung com guards/counters estáveis. Replay 39/114, build,
30 contratos host PASS. **Cuphead/r2 TESTED / FAIL visual** em duas aberturas;
log `img` confirma 130 imagens BC3 e uma BC1 nativas. BC3 1024×512 exato
Samsung e A8 60/60 PASS não reproduzem o restante. Diagnóstico limitado de
upload preparado, não fix; [continuação](data/devices/SM-S926B/2026-10-06-cuphead-upload-36/RESULTS.md).
[Evidência e causa delimitada](data/devices/SM-S926B/2026-10-06-cuphead-name-35/RESULTS.md).

**Perf6 revisado / 0038, 2026-10-06:** inspeção de código, pacotes, resultados
e origin encontrou lifecycle sem teardown, publicação do timestamp e escopo
global no ADPF/0033. Usuário autorizou resolver. Perf6-r1 preserva 0001–0037
e acrescenta 0038: mutex na inicialização, helper joinable com wake/stop,
closeSession/dlclose no último device, refcount/recriação e filtro 940.
Replay 38/114, build Android, 25 contratos host PASS. Teste do C real no
S926B: 16 ciclos, 8 presenters, 12.800 chamadas, rescan e cinco falhas PASS;
serviço ADPF simulado, GPU=0. Jogos/FPS/serviço real NOT TESTED.
[Auditoria, limites e manifest](data/devices/SM-S926B/2026-10-06-perf6-audit-34/RESULTS.md).

**0033–0037 / perf2–perf6:** candidatos compilados de ADPF, caminho CPU,
knobs GPU, opções NIR/ACO e cache persistente/MEMGUARD. Perf6 original foi
preservado, não renomeado como validado. Modo 1/all/ASTC off continuam default.
Ausência de dreno PWS no modo 2 é achado estático; causalidade do crash perf1
permanece OPEN. MEMGUARD não é OOM comprovado nesse diálogo.
[Mapa de desempenho](docs/investigations/rdr2-vulkan/performance-map-20261006.md).

**ASTC no aparelho, continuação do snapshot abaixo:** sampling UNORM 4/4 PASS;
transcode BC4/5/7 executou com a perda host prevista; qualidade segue não
aprovada e upload não teve ganho geral. Sessão RDR2 astc1 não ativou ASTC,
forçou emulação BC pelo Wrapper. [Resultados](data/devices/SM-S926B/2026-10-05-astc-device-32/RESULTS.md).

**ASTC / 0032, 2026-10-05:** fonte Lee Gao adaptada dentro do RADV, sem Wrapper
externo. BC4/5 UNORM + BC7 2D em ASTC 4×4, opt-in; BC6H/SNORM permanecem
corretos em fallback. Build Android, replay 32/110, política 292/292 e Arm host
2048 blocos PASS. Corpus de qualidade separado tem perda grande em BC7;
descriptor nativo 940, qualidade em jogo e FPS NOT TESTED. Pacote astc1 não
promovido. [Resultados](data/devices/SM-S926B/2026-10-05-astc-port-31/RESULTS.md).

**Benchmark recebido:** geom8≈lt2 em visual/FPS, segundo o usuário; perf1 deu
ERR_GFX_STATE (TESTED / FAIL). Logs integrais preservados antes de retirar ADB;
janela contemporânea foi parcialmente perdida por rotação. Causa do erro OPEN,
modo 2 não promovido. [Análise](data/devices/SM-S926B/2026-10-05-rdr2-benchmark-geom8-perf1-30/RESULTS.md).

**Documentação e benchmark / 2026-10-05:** resultados recentes consolidados
para commit/push; os resultados iniciais dos benchmarks constam acima.
Lt2 teve mais FPS que geom7 no relato. Revisão identificou guard WAIT_AVAILABLE
só no lt2 e marcadores GPU extras, não uma diferença de build O2 identificada.
Causa exata do FPS OPEN; [comparação](docs/investigations/rdr2-vulkan/geom7-vs-lt2.md).

**Geom8 / 0030+0031:** BC4–BC7 internos corrigidos e default no 940, sem
Wrapper/layer extra. Upload errado (ETC2), carriers e extent de cópia corrigidos
por A/B. Matriz final 540/540; geometria 10/10; contadores sem mudança.
Regressão 219/220 arquivos antigos iguais: diferença somente nos seis formatos
BC recém-desenhados; células nativas intactas, oracle antigo preservado.
[Resultados BCn](data/devices/SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md).

**FPS:** análise dos logs e timestamps de GPU. 0031 melhora BC4/BC5 na sonda;
BC7 sem ganho claro. Esperas após cada draw custam ~1,486 ms/256 draws contra
~0,519 ms no modo 2. Geom8 mantém modo seguro 1; **perf1 é experimento separado**,
sem PASS de FPS/estabilidade no jogo. Memória/swap também pressionados nos logs.
[Medições](data/devices/SM-S926B/2026-10-05-performance-0031-29/RESULTS.md).

**RDR2:** 0026–0029 preservados; o diagnóstico equivalente ao geom7 passou
18 min sem erro GPU. Falhas de geom2–6 abaixo são históricas, não resumo da
build atual. Visual/FPS e estabilidade ilimitada ainda abertos.

## Marcos intermediários preservados (geom2–diag3)

**0.2.5 / geom2: sondas de geometria fechadas, RDR2 local FAIL / causa OPEN.** O 0025
proposto soma ao visual5 NGG/streamout e queries compatíveis com o geometry
engine do 940, ponteiros HS/GS corretos e wave32. Sondas DXVK 9/9; geometria
10/10, sem novos erros nos contadores completos; regressão 220/220 contra
Quasar 0019. Dois streams e tess+GS grande corrigidos por alinhamento LDS
de 8 bytes, preservando wave32; 20 repetições de cada caso passaram.
Vulkan 1.4.363 no ICD e Wrapper; 227 extensões OPEN (223/209 medidos).
Mesh/task, FPS e demais jogos não revalidados.
`RADV_XCLIPSE_GE_WAVE64=1` é diagnóstico e pode reintroduzir hang de GS.
[0025](quasar/radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md) ·
[resultados](data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md) ·
[pacote](packages/quasar940-adrenotools/geom2/README.md).

**RDR2 / 2026-10-05:** diag1 sobre geom2 capturou CS 9037 pendente,
GTO=1→2, reset e DEVICE_LOST. Sem page fault novo registrado; memória
elevada não prova OOM. Primeira falha observável no guard de materialização
do winsys. Diag2 altera apenas espera de existência vs conclusão do fence,
com fallback conservador. Corrigiu o bloqueio do guard nas sondas, mas
**não resolveu o hang**: timeouts/1–0 FPS persistiram no jogo. Um page fault
posterior coincide com VA de preâmbulo destruído ainda referenciado;
investigação de lifetime em andamento, não causa inicial comprovada.
Tentativa nativa de crescimento INCOMPLETE, seguida de reboot confirmado,
sem prova de causa; teste suspenso. Inspeção sem dispatch encontrou uma
fronteira de ABI de scratch e ausência de fences de BO no submit da fonte
SGPU disponível; **nenhum novo fix do timeout**.
[Evidência](data/devices/SM-S926B/2026-10-05-rdr2-diag1-20/RESULTS.md) ·
[A/B negativo no jogo](data/devices/SM-S926B/2026-10-05-rdr2-sync-ab-21/RESULTS.md).

**RDR2 diag3 entregue:** captura no primeiro aumento de GTO mesmo sem erro
de API, histórico de sync/BO/VA e cópias limitadas de IBs recentes. Build/replay
PASS; controle de gravação sem GPU PASS. BPMD é consulta ao vivo, não snapshot
pré-reset garantido. ZIP e `XclipseOld920.zip` enviados por pedido explícito
para A/B. Execução posterior salvou primeiro GTO e 65 blobs; hang persiste.
Controle 920 old não chegou ao gameplay: opção SC waterfall desconhecida
abortou a abertura. Comparação de estabilidade INCOMPLETE, não fix.
[Controle e entrega](data/devices/SM-S926B/2026-10-05-rdr2-diag3-capture-22/RESULTS.md).

**BC1–BC3, prioridade da revisão:** **120/120 pares nativos exatos contra
Samsung com a camada original do Ludashi**, após retomada do ADB.
BC1 RGB/RGBA, BC2/BC3 UNORM/sRGB, 5 variantes, 3 APIs; guards intactos,
sem incremento nos contadores GPU completos. Produção e 0024
preservados, nenhum patch BC1–BC3 especulativo; candidato de hardening da
camada separado e não instalado. [Resultados/limites](data/devices/SM-S926B/2026-10-04-bcn-native-closure-18/RESULTS.md) ·
[candidato experimental](packages/bcn-layer/EXPERIMENTAL.md).

**Geom3 criado, experimental opt-in:** mesmo ICD geom2, companion BCn com o
0002 extra BC4–BC7. Não troca a camada original; importar o ZIP não basta para
ativá-lo. Fixture revisado de estado compute **1260/1260**, CPU staging **7/7**.
Matriz final INCOMPLETE pela queda do ADB: BC4–BC7 finais NOT PROVEN, jogos/
220 com a camada NOT TESTED. ZIP no Downloads PC, transferência ao telefone
pendente. [Guia](packages/quasar940-adrenotools/geom3/README.md) ·
[provas/limites](data/devices/SM-S926B/2026-10-04-geom3-bcn-19/RESULTS.md).

## Milestone anterior concluída

**0.2.3 (Cuphead visual): causa PROVEN e corrigido no driver.** A camada BCn e o Wrapper
dos launchers Winlator escolhem a emulação BCn só pelo driverID. Para todo driver que não é
o Samsung, emulam BC1–BC3, e essa emulação quebra o upload do DXVK 2.x
(`vkCmdCopyBufferToImage2`): blocos BC3 crus apareciam como RGBA8. O 0024 faz o 940
reportar o driverID Samsung sob o Wrapper; BC1–BC3 ficam nativos, idênticos ao stock bit a
bit. O visual5 (0022 + 0023 + 0024) corrige o Cuphead no Ludashi de fábrica e jogou 6 min
sem DEVICE_LOST. Regressão 220/220. 0023 e 0024 continuam propostos até serem numerados na
série. [Resultados](data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md) ·
[investigação](docs/investigations/cuphead-0.2.3/README.md).

## Marcos de continuidade

| Marco | Evidência e limite |
| --- | --- |
| Compute/P5 fechado no subconjunto | [Matriz](quasar/docs/compute-matrix.md), [P5 final](data/devices/SM-S926B/2026-09-20-p5-final-01/RESULTS.md) |
| Graphics funcional | [Resumo de provas](quasar/docs/graphics-evidence.md), sem CTS/global PASS |
| 0016 / confirmação S926B | [220/220 Quasar; 210/220 stock](data/devices/SM-S926B/2026-10-01-p71b-confirm-01/RESULTS.md) |
| 0017 / política p71e | [Memória/API/GPU](data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md) |
| 0018 / import GPU VA32 | [Heap importado](data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md) |
| 0019 / descriptor pool | [Fix CPU BCn e regressões](data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md) |
| 0020 / VOPD | [Compute corrigido](data/devices/SM-S926B/2026-10-02-vopd-fix-09/RESULTS.md) |
| 0021 / delay ALU | [Guard ACO e visual persistente](data/devices/SM-S926B/2026-10-02-visual-delay-10/RESULTS.md) |
| 0022 / prolog | [Fix nativo; Cuphead puro FAIL](data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md) |
| Diag6 / S926B | [Progresso de jogo nas janelas, não fix isolado](data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md) |
| 0023 recebido / S721B | [Proposta/workaround](quasar/radv-integration/mesa-26.3-devel/fix-hang-940-20261003/README.md); Cuphead/S926B: 6 min sem DEVICE_LOST no visual5 |
| 0024 / driverID sob o Wrapper | [Proposta](quasar/radv-integration/mesa-26.3-devel/wrapper-driver-id-20261003/README.md); [Cuphead correto no Ludashi de fábrica](data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md) |
| 0025 / geometria NGG do 940 | [Fechamento geom2](data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md); 9/9 DXVK, 10/10 geometria, 220/220 Quasar; jogos locais NOT TESTED nesta rodada |
| RDR2 / Vulkan | FAIL local geom2/diag1, hang/reset capturado; causa física OPEN. [Investigação](docs/investigations/rdr2-vulkan/README.md); diag2 candidato isolado |

A série consolidada permanece **0001–0022**. 0023 (hang) e 0024 (driverID) são propostos
e vão juntos no pacote visual5. O geom2 acrescenta o proposto 0025 revisado, sem mudar
a lista padrão do verificador; integrar essas propostas na série é decisão
separada de registrar o código no Git.

[Reorganização da árvore](docs/repository-layout.md) ·
[auditoria](docs/maintenance/2026-10-03-repository-audit.md).
A rodada original geom2 executou sondas e regressões nativas. A reprodução
RDR2 posterior foi operada pelo usuário; o diagnóstico não alterou configs
do launcher, caches ou saves. Mirror e canônico continuam no mesmo checkout.
