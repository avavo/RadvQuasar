# Quasar — estado consolidado do port

> Histórico integral arquivado em 2026-10-03; [estado vigente](../../../docs/current-status.md).

## 0.2.3 Cuphead visual e organização do repositório (2026-10-03)

**Milestone OPEN; nenhuma correção visual anunciada.** A sessão recente foi
consolidada na [investigação Cuphead](../../../docs/investigations/cuphead-0.2.3/README.md).
Igualar opções do Wrapper não resolveu pelo usuário. Controle stock/Quasar
com DXVK2.3 reproduziu sem descriptor buffer; sem GPL/DCC e ACO conservador
também não resolveram. São refutações específicas, não aprovação dessas
categorias inteiras. A8 básico passou na sessão reportada; nenhum A8 nas
imagens reportadas. Capturas recentes completas ainda não publicadas.

**visual1** sobre 0022+diag6: código existente preservado como addon separado,
ZIP localizado/conferido no PC, teste de isolamento no jogo sem registro.
O patch **0023 proposto** recebido no merge abaixo é outro assunto: workaround
de hang no S721B, não conclusão da milestone visual do Cuphead.

README/STATUS/índices agora separam estado vigente de histórico arquivado;
árvore e links reorganizados sem mover dados brutos, fixtures ou código de
produção. [Mapa](../../../docs/repository-layout.md) e
[auditoria](../../../docs/maintenance/2026-10-03-repository-audit.md).
Nenhum jogo/probe GPU/configuração do telefone alterado nesta manutenção.

As entradas abaixo preservam a cronologia de suas respectivas rodadas.

## 0023 proposto (2026-10-03): hang de GPU isolado e contornado — GTA SA 9 min no SM-S721B

**PROVEN no SM-S721B com GTA SA; Cuphead/SM-S926B NOT TESTED.** Proposta do colaborador para
revisar e numerar: [`fix-hang-940-20261003/`](../../../quasar/radv-integration/mesa-26.3-devel/fix-hang-940-20261003/README.md).

Isolamento, com GTA SA x86/DX9 no GameNative e uma variável por execução:

- **Batching:** diag7-split com single-CS ainda trava (~31 s). **Descartado.**
- **O que evita o hang:** `RADV_DEBUG=hang` e `RADV_DEBUG=syncshaders` passam, mas a espera
  ociosa por submit não basta (o timeout + reset do kernel libera cada travamento).
- **Captura do diag8:**
  - o ME fica parado no `WAIT_REG_MEM` sobre o fence do command buffer;
  - o `RELEASE_MEM CACHE_FLUSH_AND_INV_TS` do flush (barrier ou fim de CB) nunca escreve;
  - o pipe 3D está ocioso, sem DMA nem page fault.

**0023:** partial flush VS+PS depois de cada draw e CS depois de cada dispatch, só no 940
(`RADV_XCLIPSE_HANG_WA`, padrão 1).

| Modo | Resultado em GTA SA |
| --- | --- |
| 1 (padrão) | **9 min a 26 fps, sem DEVICE_LOST** |
| `=0` | DEVICE_LOST aos 34 s |
| `=2` (só antes do flush com TS) | Também falha |

Regressão: 220/220 contra 0022, 210/220 contra stock, ABI 9/3/0, P6 35/2/0, AHB 22/3.
Também confirma a série 0022 no SM-S721B (p71e vs 0022: 220/220).

Custo de desempenho em jogos limitados por GPU ainda não medido. Workaround, não causa raiz
isolada.
[Evidência](../../../data/devices/SM-S721B/2026-10-03-gtasa-hang/RESULTS.md) ·
[análise](../../../quasar/docs/gpu-hang-hipotesis-20261003.md) ·
[diag8](../../../quasar/radv-integration/mesa-26.3-devel/memsync-diag8-20261003/README.md).

## Diag6: Cuphead e GTA passam do hang anterior; isolamento pendente (2026-10-02)

**Fix de produção ainda NOT PROVEN.** O teste sem diagnóstico confirmou SO0022,
fences GFX presas, DEVICE_LOST e GTO214→215/GPF0, sem probes concorrentes.
Produção continua0001–0022. Diag5 CPU/native agora PASS, game NOT TESTED.
**Diag6-hang separado** reutiliza o trace/report RADV: mainIB/breadcrumbs,
SPIR-V/NIR/programaACO/prolog, descriptors/registradores/address bindings.
Default serializa submits e aborta no hang; pode alterar timing/FPS e mascarar
corrida. Não é fix. Sem avail/UF0/timeout maior; waves/PC/machine disassembly indisponíveis.
Snapshot positivo não-hang, logger, seis vertex cases e dependência finita PASS;
220/220/AHB14/14/memória256MiB preservados, GTO215 estável. Replay22+3/112,
39 testes host PASS. **Diag6 agora TESTED**: usuário passou do ponto de hang
no Cuphead e relata GTA SA funcionando no Ludashi. Capturas mostram progresso
sem FAULT/STALL e GTO215/GPF0 estáveis: Cuphead161,210s, GTA83,129s de STAT.
GTA no GameNative também progrediu por220,400s de STAT; rodada concluída pelo usuário.
Janelas de captura não medem gameplay nem provam estabilidade prolongada.
Usuário: visual corrompido no Ludashi, GTA sem artefato no GameNative; FPS não medido.
ENV difere: resourceauto/cacheBCn1 versus opaque/0, além de Proton/DXVK.
Ainda não é A/B causal. Diag7-split preparado/replay PASS, não compilado/GPU
não testado e nenhum ZIP novo enviado. HANG também reduz batch a1, evita chaining
entre command buffers e usa mutex; não atribuir o resultado só ao wait-idle.
ZIP completo **AMD_RADV_Quasar_v0.2.2_diag6.zip** no Download do telefone,
hash conferido; driver/config/cache não selecionados/alterados por nós.
Fonte/build restaurados à produção22, SO byte-identical ao0022 anterior.
Junction mantém workspace/mirror alinhados; fechamento solicitado na main,
com código, documentação e evidência sanitizada. Capturas privadas fora do Git.
Fechamento:45 testes host focados,11 shell/4 PowerShell syntax e revalidação
da evidência nativa/220readbacks PASS; sem nova execução GPU concorrente aos jogos.
[Resultados atuais e limites](../../../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md).
[Explicação do avanço e caminho para fix definitivo](../investigations/diag6-hang-recovery.md).

**As entradas abaixo são snapshots históricos.**

## 0022 / estabilidade primeiro (2026-10-02): prolog/GPL corrigido; hang pendente

Produção **0001–0022**. Duas tabelas de formato de vertex prolog ainda usavam
GFX10_3, não o descriptor/core GFX11 do 940. Samsung passa GPL/dynamic;
0021 gera frame preto. Fix parcial só resolve dynamic; **0022 resolve ambos**.
Seis casos com 1/512 draws PASS, wrong=0/guardas=0. **220/220** =0019,
triângulos/imports/AHB14/14/memória256MiB preservados, GTO214/GPF0 estáveis.
14 compute PASS; raw capturado depois de reconectar ADB, counters estáveis.
Replay22/104 PASS, rebuild SO idêntico. **Cuphead0022 TESTED / FAIL**:
PID14243, SO conferido por maps/hash; fence GFX18:15:03.183, acquireFence.184,
DEVICE_LOST18:15:05.242, GTO214→215/GPF0. ~2,49GB/93BOs populated após loss.
Usuário relata travamento mais rápido; header→loss73,995s não cronometra gameplay.
GTA0022 NOT TESTED. O fix nativo de prolog não resolveu o hang do Cuphead.

Diag5-prolog separado: recorderdiag3 + clock sob lock (underflow corrigido),
reset durante STALL e eventos de bind de prolog. Sem avail/UF0/timeout maior.
Replay22+2/112 e build PASS; ADB desconectou antes do envio/controles:
diag5 CPU/device/GPU/game **NOT TESTED**, não recomendado até validar.
Fonte/build externos restaurados à produção22; SO diagnóstico separado.
ADB reconectado; ZIP0022 completo enviado ao Download do telefone, hash conferido.
Diag5 não enviado/testado; usuário recebeu o0022 puro para gameplay.
Documentos alinhados pela junction, sem commit/push novo.
[Evidência atual e próximos controles](../../../data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md) ·
[0022](../../../quasar/radv-integration/mesa-26.3-devel/vertex-prolog-desc-20261002/README.md).

**As entradas abaixo são snapshots históricos.**

## 0021 / visual + último hang (2026-10-02): Cuphead também TESTED / FAIL

**Atualização depois da entrega:** Cuphead0021 PID16215 confirmou o SO pelo hash.
Fences GFX sem sinal às 17:14:28.469/487, acquireFence também presa;
DEVICE_LOST às 17:14:30.717, GTO213→214/GPF0. Header→loss **67,902 s**,
contra 108,859 s no 0020: ~41 s antes neste lançamento, sem controle do
mesmo instante de gameplay para provar regressão de desempenho/tempo.
~2,49 GB/87 BOs populated após loss, processo vivo/sleeping; não prova OOM.
**0021 TESTED / FAIL**, corrupção não resolvida pelo relato. Nenhum probe
rodou junto com este jogo. [Captura0021](../../../data/devices/SM-S926B/2026-10-02-visual-delay-10/capture0021/launch-summary.json).

**Cuphead 0020 TESTED / FAIL**, ICD conferido por maps/hash: corrupção constante
antes do hang, fence GFX do launcher sem sinal em 3 s às 16:36:42.145;
DXVK DEVICE_LOST às 16:36:44.354, GTO 212→213, GPF=0. Não há recorder no 0020
para identificar o CS culpado. A diferença entre não recuperar e recuperar nas
builds avail antigas não é um A/B isolado de VOPD; não atribuir regressão ao 0020.

**Produção 0001–0021**: outro guard perdido do ACO, `no_delay_alu`, aplicado
na inserção/combinação de delays. Dump do mesmo shader: ocorrências de
`s_delay_alu` 3→0, não prova da causa visual. 14 compute PASS, ABI 9/3/0,
P6 35/2/0, graphics 220/220 = 0019, AHB 14/14 e memória/256 MiB preservados.
Novo probe: **534 readbacks** em seis matrizes Samsung/0020/0021, direto e
Wrapper/BCn; **120 checks AHB** em três matrizes. wrong=0/guards=0 onde medidos,
GTO 213 estável. Layout/stride simples passam; shaders/recursos do jogo não cobertos.

ZIP **AMD_RADV_Quasar_v0.2.1.zip** no PC e `/sdcard/Download`, hash conferido.
**0021 Cuphead gameplay/visual TESTED / FAIL**; GTA0021 NOT TESTED. TF continua FAIL,
não repetido. Nenhum addon,
WAIT_AVAILABLE ou UF0 incluído; nenhuma configuração/cache do usuário alterada.
Cache BCn habilitado no ENV, mas cache hit/corrupção por cache **NOT PROVEN**.
Docs/código alinhados pela junction; alterações desta rodada sem commit/push.
[Resultados, logs escopados e reprodução](../../../data/devices/SM-S926B/2026-10-02-visual-delay-10/RESULTS.md) ·
[patch 0021](../../../quasar/radv-integration/mesa-26.3-devel/delay-capability-20261002/README.md).

**As entradas abaixo são snapshots históricos.**

## 0020 / VOPD (2026-10-02): bug nativo de GPU corrigido; jogos pendentes

**Produção 0001–0020.** O scheduler ACO ignorava `has_vopd=false` já enviado
pelo RADV para Xclipse e emitia `v_dual_mov_b32`. Reproduzido no S926B:
`robust_texel` padrão wrong=32, timeout global; só `ACO_DEBUG=nosched-vopd`
no 0019 passa. **0020 corrige o guard**, sem exigir variável nem wave64.
Sete casos compute PASS em padrão e wave64, image load/store com readback;
GTO 211→211 nesses controles. Graphics 220/220 = 0019, AHB 14/14,
ABI 9/3/0 e P6 35/2/0 preservados. Gradient/offset e 256 MiB também PASS.

Transform feedback continua **FAIL** (novo teste XFB incrementou GTO 210→211;
interrompido, resume não repetido). Corrupção e gameplay Cuphead/GTA com
0020 **NOT TESTED**: há agora fix real de GPU, mas ainda não prova de causa
dos jogos. ZIP **AMD_RADV_Quasar_v0.2.0.zip** no Download do PC e S926B,
hash conferido. Produção sem addons; avail/UF0/logger antigos não mudaram.
Docs/código alinhados pela junction; alterações desta rodada ainda sem commit/push.
[Evidência e reprodução](../../../data/devices/SM-S926B/2026-10-02-vopd-fix-09/RESULTS.md) ·
[patch 0020](../../../quasar/radv-integration/mesa-26.3-devel/vopd-capability-20261002/README.md).

**As entradas abaixo são snapshots históricos.**

## Cuphead / diag4 (2026-10-02): avail e GFX sem user fence ainda travam

**Cuphead diag3-avail TESTED / FAIL:** três sessões capturadas, +43 / +1 / +64 no GTO global;
total 108, GPF=0. O jogo continua sem FAULT do guard, mas os stalls/TDRs reais permanecem.
A janela de menu não é controle de gameplay. BOs chegam temporariamente a 6,15/6,22 GB e
caem para ~2,60 GB; várias janelas de TDR não têm BO create/destroy, e há STALL com
`waits=0 qwait=0`. Leak/GMR/fence externo/contexto culpado não estão PROVEN.

**diag4-uf1/uf0**, fora da série: mesma base avail + consulta de reset durante STALL; só UF0
retira o user fence de GFX no 940. Controles nativos ambos **220/220 = 0019**, triângulo 3/3,
AHB 14/14, imports/image-memory e dependência compute→GFX PASS; GTO **108→108**, sem FAULT.
ZIPs entregues em Download, hashes conferidos. **Cuphead UF0 TESTED / FAIL**, PID 23037:
GTO 108→133 no sampler (+25), 134 no arquivo privado posterior; STALL_CTX passa de flags=0
para **RESET=1, sem GUILTY=4** nas consultas salvas. Primeiro stall seq34879 sem waits/qwait;
BOs ~2,6 GB, todos populated. Sem user fence não é correção suficiente; não identifica culpado.
UF1/Samsung no mesmo gameplay e GTA diag4 **NOT TESTED**. Corrupção visual continua OPEN.
**Produção permanece 0001–0019**; docs/código no canônico e mirror são a mesma junction.
[Relatório e hashes](../../../data/devices/SM-S926B/2026-10-02-cuphead-memsync-08/RESULTS.md) ·
[investigação vigente](../investigations/memory-sync-investigation.md) ·
[addon](../../../quasar/radv-integration/mesa-26.3-devel/memsync-diag4-20261002/README.md).

**As entradas seguintes preservam snapshots anteriores, não o estado vigente.**

## diag3 (2026-10-02, antes do gameplay): present bloqueia; telemetria e controles prontos

**PROVEN no SM-S926B (controle A/B):** depois de um dispatch de ~800 ms, um present (submit
vazio com wait) bloqueia **795–799 ms** no Quasar, contra 0,02–0,05 ms no Samsung (6/6 cada).
O guard de materialização herdado do JimVulkan `b14b877` espera o **sinal** (`WAIT_FOR_SUBMIT`).
O JimVulkan trocou por `WAIT_AVAILABLE` em `56c6729`; com essa troca (variante `diag3-avail`) a
chamada leva 0,09–0,20 ms. É o mesmo ponto do ETIME→DEVICE_LOST do Cuphead (**SUPPORTED**).
Por que o CS não terminou em 5 s continua **OPEN**. Caches de IB herdados são código morto
(**REJECTED** como reuso antes do fence).

Addon **diag3** (fora da série):
- contadores por processo (memória Vulkan por tipo, BO/VA, imports, sync), lifetime com IDs e
  proveniência de syncobj;
- snapshot do fence de cada dependência no submit;
- forense no primeiro fault: CS, dependências, reset, page faults do fd, registradores, BPMD;
- watcher pós-falha de 20 s.

Validação: replay 19+1/110 PASS, build reproduzível, cenas 220/220 = 0019, AHB 14/14, probes
PASS. Os contadores do driver batem com o `summary` do kernel, e os controles separam "executando"
de "esperando dependência". ZIPs **Quasar-v0.1.9-diag3** e **-diag3-avail** em `Download/`; o
amostrador de 1 Hz roda no aparelho (`memsync.py`).

**Naquele checkpoint:** Cuphead/GTA com diag3 e controles Samsung NOT TESTED.
Capturas posteriores do Cuphead avail e A/B vigente estão na entrada acima.

Track B: JimVulkan agora suporta 920 e 530. Os headers do kernel mostram que **530 (M1) e 940 (M2)
têm o mesmo layout de registradores de contexto/SH** (só `PA_RATE_CNTL.PRIM_RATE` difere),
enquanto o 920 segue GFX10.3. A captura do 530 deixa 4 dos 8 registradores CVC/steering sem init.
[Investigação](../investigations/memory-sync-investigation.md) ·
[JimVulkan × Quasar](../../../docs/references/jimvulkan-xclipse-comparison.md) ·
[mapa 530/920](../../../docs/references/xclipse-530-920-portability-map.md) ·
[evidência](../../../data/devices/SM-S926B/2026-10-02-memsync-diag3-07/RESULTS.md).
**As entradas abaixo são snapshots anteriores.**

## 0019 + diag2 (2026-10-01): pool BCn corrigido; Cuphead ainda OPEN

**Série vigente 0001–0019.** Pool esgotado retornava FRAGMENTED_POOL;
a camada BCn instalada no Ludashi não recuperava e atualizava um set nulo.
Crash CPU reproduzido no 0018; 0019 retorna OUT_OF_POOL, preserva fragmentação,
corrige cleanup/limite da arena. Wrapper + BCn explícito: 4 rodadas,
256 MiB extras, 40 readbacks, wrong=0/guards=0. Native pool PASS.
Regressão **220/220 versus 0018, 210/220 stock**, AHB 14/14, imports PASS.

**Cuphead com diag1 TESTED / FAIL:** primeiro erro real é sync.materialize
ETIME após ~5,08 s, seguido de DEVICE_LOST, não o crash CPU do probe.
Guest PID491 usa ~2,42 GiB no contador GPU; pressão de memória observada,
mas leak/causa do hang NÃO provados. Corrupção constante pelo relato.
0019/diag2 nos jogos e correção visual **NOT TESTED** nesta entrega.
ZIP completo **AMD_RADV_Quasar_v0.1.9-diag2.zip** enviado ao Download do S926B,
ID Quasar-v0.1.9-diag2, hash conferido; manter auto/BCn=3/runtime, só trocar ICD.
Replay produção 19/102, diag2 19+1/107; 23 testes host PASS.
[Logs, fix, memória, reprodução e pendências](../../../data/devices/SM-S926B/2026-10-01-cuphead-pool-06/RESULTS.md).
**As entradas abaixo são snapshots anteriores; seu NOT TESTED não substitui esta atualização.**

## Ludashi (2026-10-01): Cuphead DX11/x64 e GTA DX9/x86 — renderizam, mas FAIL

**Dois jogos com Quasar 0018 registram VK_ERROR_DEVICE_LOST**, além da
corrupção visual mostrada em três screenshots. Stock sem o defeito pelo
relato e sem device loss nas janelas capturadas. Não é aprovação global/FPS.
Bitness confirmada por PE; SO instalado tem hash do 0018, não diag1.
Ludashi: Proton 11 ARM64EC, DXVK 2.3/2.3.1 GPLAsync, auto e BCn=3 nos dois
backends. Esses runtimes/modos não são idênticos ao GameNative anterior.
GTA perde o device 55,451 s após reset D3D9; não confirma intervalo universal
de 10–12 s. Crashes Java/AAudio anteriores são outros PIDs, não causa provada.
Logs de todos os buffers (~124 MB), dois apps e exit-info salvos localmente
antes de liberar ADB; integrais privados/ignorados. Screenshots e resumo publicados.
Prioridade: recursos/imagens/descriptors/endereços/lifetime/sync, **hipóteses**,
sem assumir defeito exclusivo de 32 bits, TF, BCn ou DCC pela aparência.
**Diag1 segue NOT TESTED nos jogos.** Próximo teste do usuário: só trocar ICD
no Ludashi, manter auto/BCn=3 e runtime por jogo. Coletor agora aceita
`-Package com.ludashi.benchmark`; default GameNative preservado.
[A/B por PID, imagens, configuração real e hipóteses](../../../data/devices/SM-S926B/2026-10-01-winlator-games-05/RESULTS.md).
Entradas abaixo preservam as rodadas anteriores.

## diag1 (2026-10-01): opaque/off também FAIL; primeira falha instrumentada

**GTA SA / 0018: TESTED / FAIL também com opaque + descriptorBuffer=0.**
ID e feature efetiva confirmados; device loss 12,082 s após Device reset.
Off e opaque não resolveram. Causa primária OPEN; não repetir como pendentes.

Build **Quasar-v0.1.8-diag1** separada: ring de 256 eventos, dump na primeira
falha de submit/sync/device loss, retorno bruto/errno/duração, handles, IBs
e arquivo/linha do erro. Logs em stderr/logcat, ligados por padrão.
Não é novo fix, não muda timeouts/features, não entra na série 0001–0018.
Compilação, ZIP, replay 18+1/105, parser 6/6 e sintaxe coletor PASS.
ADB voltou: logger CPU no S926B **PASS**, ligado/desligado, errno preservado,
256 eventos ordenados/oito falhas sintéticas, stderr/logcat iguais; coletor PASS.
ICD/GTA diagnóstico **NOT TESTED**. Regressores GPU do 0018 não provam o addon.
ZIP `Downloads/AMD_RADV_Quasar_v0.1.8-diag1.zip`, produção preservada.
Próximo: selecionar o ID novo, manter opaque/off e capturar a primeira falha
com `quasar/scripts/collect-gta-diag.ps1`; sem fechar jogo/limpar logcat.
[Controle, fonte, hashes e limites](../../../data/devices/SM-S926B/2026-10-01-gta-diag1-04/RESULTS.md).
As entradas abaixo são snapshots anteriores, não controles ainda pendentes.

## 0018 (2026-10-01): import FD 32-bit corrigido; GTA continua FAIL

**Série vigente 0001–0018**, Mesa `26.3.0-devel` `e1f3f372`.
Reprodutor nativo no S926B prova que o 0017 importava um descriptor heap
OPAQUE_FD fora da janela GPU de 32 bits. O 0018 propaga `RADEON_FLAG_32BIT`
do memoryType no 940, valida high32 e preserva 0016/RMILAYOUT e 0017.
Dispatch do heap importado passa em três offsets, wrong=0/guards=0.
Matriz descriptor: 13 PASS / 1 SKIP; replay: 18 patches / 100 arquivos.
Regressão: **220/220 contra 0017, 210/220 contra stock**; triângulo 10/10
por ICD, AHB 14/14, ABI 9/3/0, P6 35/2/0, P7.2 com os mesmos limites.

**GTA SA / 0018: TESTED / FAIL com descriptorBuffer=1 e =0.** Segundo
lançamento confirma que o DXVK leu `DXVK_CONFIG` corretamente e ainda perdeu
o device 11,407 s após reset. Off sozinho não resolve; o fix nativo não é
atribuído ao hang. O A/B auto → opaque proposto nesta rodada falhou depois;
o resultado e o addon diagnóstico estão na entrada diag1 acima.
ZIP novo `Downloads/AMD_RADV_Quasar_v0.1.8.zip`; 0.1.7 preservado.
Repo local `Documents/xclipse` inspecionado: SGPU/timeout estático analisado,
sem root/flash e sem tratar comentário stale como prova do watchdog instalado.
[Fix, regressão e dois testes GTA](../../../data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md).
As seções abaixo preservam os marcos/rodadas anteriores.

## GTA SA no S926B (2026-10-01): device loss no Quasar — TESTED / FAIL

GameNative/Bionic, Proton 10 ARM64EC-2, DXVK 2.7.1 GPLAsync, Quasar 0017/r2,
memória auto: jogo inicia e há imagem 3D; depois frames e uso da GPU caem
a zero, com áudio/processo ativos. Recusa de dma-buf do 0017 observada.
Com `DXVK_LOG_LEVEL=info`, dois lançamentos registram `VK_ERROR_DEVICE_LOST`
na submissão/WSI, ~10 s após reset D3D9. **Samsung agora capturado:** continua
apresentando após reset, sem device loss na janela; mesmo contêiner segundo
o usuário. `BadImplementation`/Present aparece nos dois, não isola a causa.
DXVK ativa descriptor buffers no Quasar (1), não no Samsung (0); desligar
somente essa feature é o próximo A/B, ainda NOT TESTED. Causa OPEN, sem fix.
Não declarar 60 fps funcional pelos counters iniciais/overlay retido.
[A/B, evidência e próximos controles](../../../data/devices/SM-S926B/2026-10-01-gta-sa-dxvk-info-02/RESULTS.md).

## P7.1e confirmado no SM-S721B (2026-10-01): TestD3D x86 a 55–60 fps com "auto"

**Ganho atribuído ao fix de memória p71e incorporado no 0017.** A medição
com o ICD p71e original confirma o mecanismo no cenário abaixo; não é um
teste de FPS do binário 0017/GTA SA no S926B. A política principal coincide
no 940 padrão, mas há diferenças pontuais de implementação:

- **Configuração:** GameNative (`app.gamenative`), contêiner Bionic, `wrapper-gamenative`,
  proton-10.0-arm64ec, "Memory Resource Type" = **auto**.
- **Resultado:** o TestD3D.exe (x86, DX9, DXVK 2.7.1) passou de 1,6 fps (p95 ~640 ms, com
  p70n/p71a/p71b/p71d) para **55-60 fps** (p95 ~19 ms, GPU 22-48 %).
- **Log:** `radv: Xclipse: refusing foreign dma-buf (exporter 'system-uncached') in
  vkGetMemoryFdPropertiesKHR; Wrapper 'auto' falls back to opaque fd.`
- **Regressão:** p71b vs p71e 220/220; stock vs p71e 210/220; ABI 9/3/0, P6 35/2/0;
  `vk_ahb_probe` 22/3, o mesmo perfil do stock.
- **Fonte original do p71e:** diff contra a série até 0015 em
  [p71e-original-source.diff](../../../quasar/radv-integration/mesa-26.3-devel/p71f-memory-policy-20261001/p71e-original-source.diff),
  só para referência e fora da série. O 0017 continua sendo o patch ativo.

[Resultados](../../../data/devices/SM-S721B/2026-09-29-level2-gamenative/RESULTS.md) ·
[revisão da fonte e escopo](../../../quasar/docs/p71e-source-review-20261001.md) ·
[análise do Wrapper](../../../quasar/docs/level2-20260929/informe-opus-wrapper-auto.md)

## P71f (2026-10-01): fix de memória p71e integrado como patch 0017

**IMPLEMENTED / PROVEN no SM-S926B para os casos de API/GPU medidos.**
Recriada a política p71d/p71e: foreign DMA_BUF recusado antes do winsys,
AHB host-visible recusado, tipos importáveis coerentes, opaque preservado.
Nosso **0016/RMILAYOUT=1 foi mantido**; não usamos o default antigo do ZIP.
Overrides por ambiente e propriedade Android passaram, inclusive precedência.

Série ativa **0001–0017**, replay pristine conferido: 17 patches, 98 arquivos
iguais ao build. Regressão: **220/220 contra 0016; 210/220 contra stock**;
triângulo 10/10 em cada ICD, ABI 9/3/0, P6 35/2/0. AHB 14/14, opaque placed
CPU↔GPU e dma-buf nativo roundtrip passam; ZIP stripped carregado pela HAL.
Probes P7.2 mantêm os mesmos limites, sem piora nem correção de TF/imagens.

Pacote local `Downloads/quasar940-p71f-0017.zip`; nenhum app/sistema recebeu
instalação. **FPS do 0017/Wine/WoW64/auto real do Wrapper no S926B: NOT TESTED.**
A fonte original foi publicada depois no PR #4; revisão disponível acima.
Reconstrução funcional, sem alegação de identidade de fonte/binário.
[Fix e evidência](../../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md) ·
[auditoria inicial do ZIP](../../../data/devices/SM-S926B/2026-10-01-p71e-package-audit-01/RESULTS.md).

**Primeira tentativa de GTA SA no S926B:** no GameNative/Wine 9.2 x86_64 parou com
`File is not found. (wine)`, status 255, antes do Vulkan. O ZIP v0.1.7 contém
o SO stripped 0017 correto; o SO efetivamente instalado/carregado no app
ainda não foi identificado por hash. Esse erro de Wine foi superado na
tentativa posterior registrada no topo; não explicava a falha gráfica nova.
[Diagnóstico e identidade do pacote](../../../quasar/docs/p71e-source-review-20261001.md).

**Pacote atualizado em Downloads:** `AMD_RADV_Quasar_v0.1.7.zip`, nome
interno `Quasar-v0.1.7-0017-r2`, versão de pacote 2. Reempacotamento apenas:
SO 0017 inalterado, original em backup, sem instalação no app.
[Metadados, hashes e seleção](../../../packages/quasar940-adrenotools/README.md).

## P7.2 (2026-10-01): auditoria DXVK de 64 bits — compatibilidade OPEN

Sem alterar o ICD 0016, probes novos no **SM-S926B** encontraram dois limites
reais: transform feedback/counter/query falham (stock passa); quatro casos de
imagem/texel/null em compute ACO falham no padrão e passam com wave64 exigida.
SSBO OOB/null e UBO/SSBO dynamic + array não uniforme de quatro slots + dispatch
indireto passam. Não é PASS global de robustness2/descriptor indexing.

Anúncios coletados: Quasar 223 extensões/440 campos booleanos, stock 154/314;
184 formatos core por driver, limites, queues, heaps/tipos. DXVK oficial
v2.7.1/v3.1.1 exige BC e swapchain que este build nativo não anuncia;
**o caminho GameNative usa Wrapper**, não se confunde com o ICD sozinho.
Não houve ainda ganho de compatibilidade nem correção especulativa.

Regressão: **Quasar 0016 × stock 210/220; ICD anterior × 0016 atual 220/220;
stock × stock 220/220**. O 220/220 do patch 0016 sempre foi entre ICDs, não
contra stock. Triângulo stock/Quasar 10/10 cada; ABI 9/3/0, P6 35/2/0 intactos.
32 bits/WoW64 adiados por pedido do usuário. S721B não conectado nesta rodada;
Nível 2/Winlator no S926B e os demais caminhos de DXVK continuam NOT TESTED.

[Auditoria/matriz](../../../quasar/docs/dxvk-compatibility.md) ·
[resultados e reprodução](../../../data/devices/SM-S926B/2026-10-01-p72-dxvk-audit-01/RESULTS.md)

## Marco atual (2026-10-01): driver reproduzido do repositório e confirmado no SM-S926B; patch 0016

**PROVEN no SM-S926B.** O ICD compilado nesta máquina só com o Mesa oficial
`e1f3f372` e os patches versionados (832/832, 0 warnings) reproduz tudo o que
P6.9c–P7.1b mediram no SM-S721B:

- **Triângulo:** 40/40 com os padrões do ICD. Com `RADV_XCLIPSE_CVCINIT=0`, 2/20,
  e as falhas são as assinaturas de setembro neste mesmo aparelho
  (`fs=206/186` no pequeno, `fs=704/544` no grande): o bloco `CVC_*` é a causa
  também aqui.
- **Nível 1:** 210/220 idênticos ao stock, com as mesmas 10 diferenças e a mesma
  única diferença de capacidade do S721B; stock × stock 220/220.
- **Compute:** ABI `9/3/0`, P6 `35/2/0`, iguais ao P5.2.
- **Patch 0016:** `CB_RMI_GL2_CACHE_CONTROL` no layout do 940 por padrão. O
  valor capturado no command stream passa de `0x00880004` (regressão do 0007) a
  `0x00800040`, igual ao stock. Nível 1 220/220 contra o ICD anterior, triângulo
  e compute inalterados. `RADV_XCLIPSE_RMILAYOUT=11` volta ao 0007 para A/B.

ICDs: `icd_p71b` (repo) `ff1379b0…`, `icd_p71b_0016` `aa5c4c96…`. O aparelho tem
root (KernelSU) desde esta data; os testes não o usaram.

[Resultados](../../../data/devices/SM-S926B/2026-10-01-p71b-confirm-01/RESULTS.md) ·
[patch 0016](../../../quasar/radv-integration/mesa-26.3-devel/rmilayout-default-20261001/README.md)

## Revisão (2026-10-01): série de patches reaplicada do zero, docs atualizadas

> Atualização no mesmo dia: o primeiro e o último item das pendências abaixo
> foram resolvidos pelo marco acima (0016; confirmação no S926B).

A série **0001–0015** foi reaplicada sobre um Mesa `e1f3f372` limpo (fetch
raso do repositório oficial), na ordem documentada:

- 0001–0013 e 0015 aplicam com `git apply`;
- **0014 só aplica com `--recount`**: o cabeçalho declara `+722,13` e a
  mensagem diz 6 inserções, mas o corpo tem 5. O binário `icd_p71a/p71b` não é
  afetado (veio da árvore de build), mas a série não reproduz sem a flag. A
  linha que falta não se recupera pelo repositório: regenerar 0014 da árvore;
- o header de ctx init após 0008 tem as mesmas 632 entradas da cópia em
  `p69c-register-layout-20260927/`.

Pendências que esta revisão deixou explícitas:

- a mudança de posição de bits do P6.9 parte 2 (`CB_RMI_GL2_CACHE_CONTROL`) é
  regressão confirmada pela auditoria e **ainda está ativa por padrão**;
  `RADV_XCLIPSE_RMILAYOUT=10` corrige;
- `p63/0001` é registro histórico, não parte da série (`p63/0002` já o contém);
- SHA-256 do `icd_p71a`/`icd_p71b` não está registrado;
- tudo de P6.9c em diante foi medido só no SM-S721B.

[Índice da série, ordem e linhagem dos ICDs](../../../quasar/radv-integration/mesa-26.3-devel/README.md)

## Atualização (2026-09-30, P7.1b): texturas BC honestas — lixo do NieR:Automata

**Testado no SM-S721B** (`icd_p71b.so`, patch 0015, pacote `quasar940-p71b.zip`, nome
"Quasar940-P71b").

- **Sintoma:** um vídeo do NieR:Automata mostrava o logo Square Enix correto e depois blocos
  de lixo.
- **Causa:** o RADV anunciava `textureCompressionBC = true`, mas BC4-BC7 não tinham nenhuma
  feature de formato. A unidade de textura do 940 só decodifica BC1-BC3, e o decodificador
  por GPU (`radv_meta_bc_decode.c`) depende de `pdev->emulate_bc`, que nunca era atribuído:
  a atribuição se perdeu na recuperação de 22-09 e não está no 0001. O DXVK então usava
  texturas BC5/BC7 que o driver não amostra.
- **Por que o Nível 1 não pegou:** a cena `tex_bc` passava porque o stock também não tem
  BC4-BC7, e os dois pulavam esses formatos.
- **Correção:** `textureCompressionBC` segue `emulate_bc`, que fica desligado por padrão
  (`RADV_XCLIPSE_BC_EMULATION=1` o liga para testes). O Wrapper emula BCn, como com o
  driver Samsung, que também reporta `textureCompressionBC=0` com BC1-BC3 amostráveis.
- **Regressão:** p71a vs p71b 220/220 byte a byte; stock vs p71b 210/220, e as diferenças
  de CAP caíram de 57 cenas para 1; ABI `9/3/0`, P6 `35/2/0`; `vk_ahb_probe` 30/30.

**Aberto — jogos de 32 bits:** o TestD3D do GameNative (x86, DX9) roda a 1,6 fps com
"Memory Resource Type" auto/dmabuf/ahb e a 60 fps com **opaque**. Sob WoW64, o Wrapper
coloca toda a memória host-visible em dma-bufs de `/dev/dma_heap` (ou AHB) importados, e
memória importada é lenta no 940 (causa física ainda não isolada).

Contorno: usar **opaque**. A correção no driver ainda não foi testada:

- p71d recusa import/export host-visible;
- p71e recusa dma-bufs estrangeiros em `vkGetMemoryFdPropertiesKHR`, e o "auto" cai no
  opaque.

Análise: [informe-opus-wrapper-auto.md](../../../quasar/docs/level2-20260929/informe-opus-wrapper-auto.md).

O `build-icd.ps1` foi corrigido: o reconfigure do meson (após instalar o Git) precisa de
ninja/glslang no PATH, e o pipeline não aborta mais o ninja.

## Marco atual (2026-09-29, P7.1): Nível 2 — imagem na tela no GameNative

**PROVEN no SM-S721B** (`icd_p71a.so`, patch 0014, pacote `quasar940-p71a.zip`, nome
"Quasar940-P71"). Um teste DX11 (DXVK) roda na tela no GameNative (`app.gamenative`,
contêiner Bionic, driver gráfico `wrapper-gamenative`, versão Quasar940-P71) a 60 fps,
com o driver carregado pelo adrenotools como módulo HAL.

Bug corrigido: no 940 o heap GTT é o único heap e era criado com flags 0, então nenhum tipo
de memória era DEVICE_LOCAL. A WSI do Mesa no Wrapper abortava em `wsi_select_memory_type`
("No memory type found"). Agora: 9 tipos / 2 heaps, como o stock. Nível 1 inalterado (p70n vs
p71a 220/220 byte a byte; stock vs p71a 210/220), compute ABI `9/3/0`, P6 `35/2/0`,
`vk_ahb_probe` 30/30 (import AHB OPTIMAL/LINEAR, dma-heap, fd opaco, export AHB; o stock faz
22/3). No Winlator Ludashi 4.1 (`com.ludashi.benchmark`) o teste fecha em
`vkGetPhysicalDeviceSurfaceFormatsKHR` também com o driver Samsung: é configuração
do app, não do driver.

[Resultados](../../../data/devices/SM-S721B/2026-09-29-level2-gamenative) ·
[sondas AHB](../../../data/devices/SM-S721B/2026-09-29-level2-probes) ·
[patch 0014](../../../quasar/radv-integration/mesa-26.3-devel/p71-level2-20260929/0014-p71-devicelocal-gtt-heap.patch)

## Marco anterior (2026-09-28, P7.0): Nível 1 — 210/220 resultados gráficos idênticos ao stock

**PROVEN no SM-S721B, sem nenhuma variável de ambiente** (`icd_p70n.so`, patch 0013).
Bateria nova `quasar/tools/vk-scenes.c` (57 cenas: texturas, depth/stencil, blending,
MSAA, indexado/instancing/indirect, MRT, clears, cópias, blits), cada uma comparada byte a
byte com o driver Samsung: **69/220 → 210/220**; os 10 restantes são capacidade que o stock
não tem, valores fora do intervalo ou ±1 de arredondamento em blit/resolve/aniso.

Nove bugs corrigidos: runs de registros DB espalhados pelo mapa MGFX (depth apagava a cor),
alfa forçado pelo bit 20 de P6.5, NGG culling (draws grandes perdidos), blending com
32_ABGR (agora FP16_ABGR + export 4×f32 com bit 23, como o stock), pares de VGPR no mesmo
banco no export, FMASK/DCC em MSAA, `CB_COLOR_ATTRIB` Samsung para 2×, alpha-to-coverage e
depth bias D16. Filtro linear em 16-bit norm/32-bit float/depth e MSAA 8× removidos (o
hardware não faz; o stock também não anuncia). Compute ABI `9/3/0`, P6 `35/2/0`, triângulo
alternado 10/10, tudo determinístico em execução repetida.

[Resultados](../../../data/devices/SM-S721B/2026-09-28-p70-level1/RESULTS.md) ·
[patch e ferramentas](../../../quasar/radv-integration/mesa-26.3-devel/p70-level1-20260927/README.md)

## Marco anterior (2026-09-27, P6.9f): cor real e heap corrigidos — shaders de cor idênticos ao stock

**PROVEN no SM-S721B, sem nenhuma variável de ambiente** (`icd_p69f.so`, patches 0010–0012):

- **Export de cor (0012):** o 940 só lê o primeiro VGPR de um export 16-bit empacotado
  (`0.25/0.5/0.75/1.0` saía `40 80 40 80`). No 940 os formatos 16-bit ABGR passam a
  `32_ABGR` (quatro canais sem empacotar). `const4`, gradiente de `gl_FragCoord`, varying
  interpolado e o triângulo: **0 pixels diferentes do stock** em 12/12 comparações. O "fix"
  de P6.5 (bits 20+21) forçava B=0/A=1 e era coincidência do vermelho.
- **Heap (0011):** o preâmbulo gráfico (1201 dwords medidos) era escrito num buffer de 512;
  `ac_pm4` só checa com `assert`, desligado em release. 689 dwords sobre o heap em todo
  `vkCreateDevice` desde P6.3 — a causa do `free(0x2a9)` e do SPIR-V corrompido.
  malloc_debug: 20/20 corrompidos antes, 0 depois.
- **Compute com os scripts originais:** ABI `9/3/0` e P6 `35/2/0`, idênticos ao S926B P5.2.

[Resultados](../../../data/devices/SM-S721B/2026-09-27-p69f-01/RESULTS.md) ·
[patches](../../../quasar/radv-integration/mesa-26.3-devel/p69c-register-layout-20260927/README.md)

## Marco anterior (2026-09-27, P6.9d): CVC ligado por padrão; export de cor não constante quebrado; heap corrompido

- **CVC por padrão (patch 0010), PROVEN no S721B:** sem nenhuma variável, 50/50 triângulos
  corretos; com `RADV_XCLIPSE_CVCINIT=0`, 14/20, com as falhas de P6.7–P6.9.
- **Não há sombreamento 2×2:** com saída dependente do pixel o Quasar faz `fs=4096` como o
  stock; `312`/`1024` só aparecem com cor constante.
- **Novo bloqueio real:** com `gl_FragCoord` ou um varying na cor, a imagem sai errada
  (R e B sempre 0). Só a cor constante de P6.5 estava certa. Anterior a P6.9c (mesmo
  padrão no `icd_ref`). Bloqueia qualquer shader real.
- **Compute sem regressão** (ABI `9/3/0` idêntico ao S926B; P6 `34/1/2`, as 2 falhas
  explicadas por crash de CPU). Dois crashes pré-existentes no S721B: `free(0x2a9)` em
  `ac_destroy_perfcounters` e SPIR-V com número mágico sobrescrito — corrupção de heap.

[Resultados](../../../data/devices/SM-S721B/2026-09-27-p69d-01/RESULTS.md)

## Marco anterior (2026-09-27, P6.9c): causa da variabilidade do rasterizador encontrada — bloco CVC Samsung não inicializado

**PROVEN no SM-S721B; confirmação no SM-S926B pendente.** Os dwords de contexto
`0xdd..0xe3`, que o decoder de P6.8 chamava `PA_SC_CLIPRECT_*_EXT`/`UNNAMED`, são
no 940 o bloco exclusivo Samsung `CVC_*` (binning com buffer de visibilidade e
`ALLOW_SKIP_BIN`), segundo o próprio `gc_10_4_0_offset_m2.h`/`_sh_mask_m2.h` do
kernel. O stock os zera no preâmbulo; o Quasar nunca os escrevia, e como
`CLEAR_STATE` é no-op no MGFX, herdava o estado do cliente anterior.

Com eles e `PA_SC_TILE_STEERING_OVERRIDE` zerados no ctx init
(`RADV_XCLIPSE_CVCINIT=1`): **143/143** triângulos corretos (pequeno e grande),
contra **50/67** sem o fix. Depois de uma execução stock: 0/141 falhas com o fix
e 16/62 sem ele (Fisher ≈ 10⁻⁹). As falhas sem o fix reproduzem as assinaturas de
P6.7–P6.9: `fs=206`/`red=752`, `fs=704`, zero fragmentos e travamentos.

**Corrige a leitura de P6.7–P6.9:** com imagem 100% correta, o Quasar conta
`fs=312` (pequeno) e `fs=1024` (grande), ~1/4 do stock. `312` era cobertura
completa; só `186`/`206`/`704`/`544`/`128` eram parciais. Possível sombreamento
2×2, NÃO TESTADO.

A mesma sessão auditou o layout de registradores contra o header do 940:
[auditoria](../../../quasar/docs/register-layout-audit-20260927.md). O fix #1 de P6.9
(posições GFX11 em `CB_RMI_GL2_CACHE_CONTROL`) contradiz o header e a captura
stock; `SPI_SHADER_PGM_RSRC4_GS` era escrito no layout errado (`0x003cffff`).
Os dois têm knob (`RMILAYOUT`, `RSRC4GS`): sem regressão sobre o CVC, sem efeito
no sintoma. Os três knobs seguem desligados por padrão até a confirmação no S926B
e a regressão compute P5.2.

[Resultados e dados brutos](../../../data/devices/SM-S721B/2026-09-27-p69c-01/RESULTS.md) ·
[patches, build e scripts](../../../quasar/radv-integration/mesa-26.3-devel/p69c-register-layout-20260927/README.md)

## Marco anterior (2026-09-24, P6.9 parte 2): padrão por tile identificado, dois fixes de cache-policy (ainda não é a causa)

> **Corrigido por P6.9c:** os blocos eram bins pulados pelo bloco Samsung
> `CVC_*`; `fs=1024`/`312` eram cobertura completa. A mudança de posição de
> bits está errada (layout GFX10.3 no 940; `RMILAYOUT=10` corrige), a de valor
> está certa. O próximo passo `CBGL2` abaixo ficou sem objeto.

**P6.9 permanece ANALYZED / OPEN.** Corrige a leitura de P6.7: rodando
`QUASAR_BIG_TRIANGLE=1` (sem ápice estreito na viewport), o mesmo tipo de
perda de fragmentos aparece — sempre como **bloco retangular alinhado a
16/32 pixels**, nunca como gradiente suave perto de um ápice. Mais forte:
capturas independentes com o mesmo `fs_invocations` produzem a **mesma
imagem byte a byte** (4/4 capturas `fs=704` com SHA-256 idêntico) — não é
ruído por pixel, é a seleção de um entre poucos resultados discretos e
internamente determinísticos.

Decodificando `CB_RMI_GL2_CACHE_CONTROL` contra a captura já existente do
P6.8: stock usa `COLOR_RD_POLICY=UNCACHED_RD(2)`, Quasar usava
`CACHE_NOA(1)`. Dois bugs reais de encoding corrigidos em `ac_cmdbuf.c`,
mesma classe do fix de descritor do P6.6 — `info->gfx_level` (mascarado
GFX10_3 neste chip híbrido) usado onde o hardware real de cache é GFX11,
corrigido para `info->desc_gfx_level`: (1) o valor numérico de
"no-allocate" difere entre GFX10 e GFX11 no silício real; (2) a posição de
bits de `COLOR_WR_POLICY`/`DCC_WR_POLICY` também difere. Um terceiro
diagnóstico, `RADV_XCLIPSE_PS_PARTIAL_FLUSH` (dreno de shader-engine que o
código já pede mas nunca materializa no IB capturado), também testado.

**Os três: REJECTED para a variabilidade de `fs_invocations`** — 10
execuções por geometria, mesma distribuição já conhecida (186/206/312/0
pequeno; 704/544/128/0 grande, 1/10 acerto casual em 1024), sem hang, sem
regressão. Os dois fixes de `ac_cmdbuf.c` foram mantidos (correção
independente e evidenciada); o diagnóstico ficou desligado por padrão.

[Relatório integral, tabelas de cobertura e capturas RGBA](../../../data/devices/SM-S926B/2026-09-24-p69-cachepolicy-02/RESULTS.md) ·
[evidência gráfica](../../../quasar/docs/graphics-evidence.md#0s-p69-parte-2--padrão-de-blocos-por-tile-e-dois-fixes-de-cache-policy-2026-09-24) ·
[patch](../../../quasar/radv-integration/mesa-26.3-devel/p69-cachepolicy-fix-20260924)

Próximo passo identificado, não testado: `RADV_XCLIPSE_CBGL2=1` (knob já
existente, nunca exercitado, troca STREAM+NOA por LRU completo no cache
GL2 de CB/DB).

## Marco anterior (2026-09-24, P6.9 parte 1): eixo D de contexto rejeitado, BOs pós-submit identificados

**P6.9 permanece ANALYZED / OPEN**, mas duas hipóteses candidatas que §0q
(P6.8) deixou em aberto foram fechadas. Ferramenta nova
`quasar/tools/vk-triangle-context-matrix.c`: dentro de **um único processo
e `VkInstance`**, cria e destrói um `VkDevice` inteiro (logo um contexto de
kernel `AMDGPU_CTX_OP_ALLOC_CTX` genuinamente novo, confirmado por citação
de código em `radv_device.c:1599`/`ac_linux_drm.c:321`, não suposição) a
cada iteração, e desenha o triângulo. Isola o eixo "contexto novo dentro do
mesmo processo" que P6.8 explicitamente não tinha testado.

Controle stock: 10/10 `fs_invocations=1152` (valida a ferramenta). Quasar,
dois lotes independentes de 10 iterações, mesmo ICD `icd_fbflush.so`
(SHA-256 inalterado — nenhum código do driver mudou): `186,186,206,206,
206,206,206,206,206,206` e `186×10` — **0/20 PASS**, exatamente a mesma
assinatura 186/206 já conhecida de todo P6.7/P6.8, `guard_violations=0` e
`status_word` correto em todas as 20. **Contexto de kernel residual dentro
do processo: REJECTED** como explicação isolada.

Os dois BOs pós-submit que P6.8 encontrou variando sem identificar
(`analysis/bo-equivalence.tsv`) foram identificados cruzando tamanho/VA/
momento de captura com o código-fonte do harness: são `image_mem` e
`readback_mem` — **o próprio resultado do render**, não metadado oculto.
As outras 13 BOs pré-submit continuam byte-idênticas em 10/10; não há BO de
metadata/tile-bin desconhecida dentro do `bo_list` já capturado.

Restam não testados: primitive export real pré-rasterizador, comandos
implícitos do kernel fora do `bo_list`/IB observado, estado interno de
binning/tile/cache do silício, e a compatibilidade P5.2 no ICD gráfico.

[Relatório integral, tabela de classificação das 15 BOs e logs brutos](../../../data/devices/SM-S926B/2026-09-24-p69-context-bo-01/RESULTS.md) ·
[evidência gráfica](../../../quasar/docs/graphics-evidence.md#0r-p69-parte-1--eixo-d-de-vida-útil-e-identificação-dos-bos-pós-submit-2026-09-24)

## Marco anterior (2026-09-23, P6.8): sequência e vida útil auditadas — causa ainda não provada

**P6.8 permanece OPEN / ANALYZED, não PASS-A nem PASS-B.** No S926B,
Samsung stock deu triângulo correto em 10/10 processos novos, 10/10
reenvios do mesmo CB e 10/10 CBs novos no mesmo processo. Quasar teve
resultado variável (no primeiro lote fresh, `fs=206,312,186,186,186,186,
186,206,206,186`; só o run 02 teve 1152 pixels vermelhos e zero errados).
`copy_mismatch=0` e `guard_violations=0` permaneceram em todos os runs
completados.

A captura agora inclui **todos os IBs submetidos**, os chunks DRM CS e o
preâmbulo indireto Quasar de 1232 dwords que P6.7 não tinha incluído. Em
10 runs Quasar, todos os 13 artefatos BO pré-submit foram byte-idênticos;
só dois BOs de saída pós-submit variaram. Ainda mais forte: o **mesmo CB**
reenviado dez vezes no mesmo processo/contexto apresentou
`fs=206,206,186,206,186,206,206,186,206,186`, com IBs diretos 24/672
dwords idênticos em cada submissão. Isso não demonstra igualdade de
metadata interna do kernel/GPU.

`PA_SC_RASTER_CONFIG`, AA/mode, clip, viewport e scissors físicos
coincidem com stock após incluir o preâmbulo. Três A/B reversíveis de
10× por fase (`EMIT_MEM_SYNC`, guard-band stock e par stock
`RELEASE_MEM`+`ACQUIRE_MEM`) falharam em estabilizar o triângulo; um teste
isolado de `VGT_SHADER_STAGES_EN` stock travou o processo e foi descartado.
O BPMD público do kernel funcionou em 10 runs Quasar, mas seu snapshot
pós-draw de MMIO global não expõe primitive export/metadata de raster e
não deu assinatura causal; dumps brutos com dados de BO/task não foram
versionados, apenas extração sanitizada.
Nenhum fix especulativo foi promovido. Contexto recriado no mesmo processo,
primitive export real e metadata/tile internos ainda não foram isolados;
P7 herda esse blocker. **Corrige a leitura de P6.7 abaixo:** IB de draw
idêntico não prova impossibilidade de correção via sequência/estado.

[Relatório integral, matrizes, imagens, hashes e A/B](../../../data/devices/SM-S926B/2026-09-23-p68-raster-01/RESULTS.md) ·
[evidência gráfica](../../../quasar/docs/graphics-evidence.md#0q-p68--sequência-completa-observável-e-vida-útil-2026-09-23)

## Marco anterior (2026-09-23, P6.7): variabilidade do rasterizador investigada — causa não isolada

**Não é PASS.** O objetivo do P6.7 era eliminar a variabilidade de
`fs_invocations` (186/206/112/0) e chegar ao comportamento determinístico
`1152` do controle stock. Três hipóteses diretamente testáveis foram
descartadas com evidência direta — uma delas revelou um risco real de hang
— mas a causa raiz não foi isolada.

**O achado mais importante:** capturado o command buffer real de duas
execuções consecutivas do mesmo comando — uma com `fs_invocations=206`,
outra `186`. Os 672 dwords de dados são **byte a byte idênticos** entre as
duas. O mesmo comando, no mesmo hardware, produz resultados diferentes.
Isso exclui diferenças **dentro desses 672 dwords** como explicação para
aquele par de resultados; não exclui preâmbulo indireto, metadata, contexto
ou outra sequência de comando que possa corrigir o problema. `QUASAR_ROW_MAP` mostra
que o padrão não é ruído aleatório: a cobertura é idêntica linha a linha até
perto do ápice do triângulo, onde corta numa fronteira que varia de
execução para execução.

Testado e descartado: (1) corrida entre múltiplos bins — decodificado o
registro de binning real e confirmado que a imagem inteira (64×64) cabe num
**único bin** de 128×128, corrida entre bins é estruturalmente impossível
aqui; (2) desabilitar binning como correção — **travou o processo de teste**
(recuperável, aparelho não afetado — mesma classe de risco já visto no
P6.4), prova que binning não é opcional neste chip; (3) forçar uma barreira
de sincronização real logo após o draw (imitando o `RELEASE_MEM`+
`ACQUIRE_MEM` imediato que o stock tem e o Quasar não) — sem efeito na
variabilidade.

Interpretação de P6.7: a perda de fragmentos foi observada antes da cópia;
atribuir a causa ao rasterizador de função fixa, ou declará-la inalcançável
por comandos/estado, era hipótese, **não prova**. P6.8 verificou partes
adicionais da sequência sem achar causa. Classificação **ANALYZED, não PROVEN**.

`vkCmdCopyImageToBuffer`/color export (P6.5/P6.6) permanecem intactos:
`copy_mismatch=0` e `guard_violations=0` em toda execução, independente da
variabilidade de `fs_invocations`. Compute P5.2 intacto (11/11 execuções
numericamente corretas). Controle stock intacto.

[Detalhe completo, prova de IB determinística e as três hipóteses testadas](../../../quasar/docs/graphics-evidence.md#0p-p67--variabilidade-do-rasterizador-investigada-a-fundo-causa-não-isolada-2026-09-23) ·
[patch e README](../../../quasar/radv-integration/mesa-26.3-devel/p67-rasterizer-variability-20260923)

## Marco anterior (2026-09-23, P6.6): `vkCmdCopyImageToBuffer` corrigido — leitura de imagem por descritor funcionando

**A cópia de imagem para buffer (`vkCmdCopyImageToBuffer`) está provada
byte a byte correta.** Isso fecha um defeito muito mais antigo que este
marco — "ler uma imagem por descritor retorna zeros neste aparelho",
documentado desde o início da investigação gráfica (P6/P6.2) como um bug
real mas separado do bloqueio do triângulo. Reproduzido isoladamente com
`QUASAR_CLEAR_IMAGE=1` (só `vkCmdClearColorImage` + cópia, sem nenhum
pipeline gráfico), confirmando que o defeito é completamente independente
de tudo que P6.3/P6.5 já fecharam.

Causa: um bloco de log `[TEX_DESC]` que dumparia o descritor real de
textura existia no código mas nunca executava (código morto, já registrado
como defeito conhecido). Reativado, revelou que o campo `FORMAT` do
descritor de textura era calculado com `gfx_level` mascarado
(GFX10_3=código `56` para `R8G8B8A8_UNORM`) em vez de `desc_gfx_level`
(GFX11 real=código `42`) — um campo que **já existia no código, com
comentário próprio dizendo "Use for descriptor (V#/T#) encoding"**, e que já
era usado corretamente para descritores de buffer (por isso compute sempre
funcionou), mas nunca tinha sido conectado à função que constrói
descritores de imagem/textura. Endereço, largura, altura, tipo e swizzle no
descritor já estavam corretos — só o código de formato usava a tabela da
geração errada de hardware, fazendo a unidade de textura real (GFX11) não
reconhecer o formato e retornar zero.

Corrigido em dois pontos de `ac_build_gfx10_texture_descriptor()`
(`ac_descriptors.c`). Confirmado com uma nova instrumentação que compara o
buffer de readback **diretamente** contra um snapshot ao vivo da imagem
(não só contra o triângulo ideal): `copy_mismatch=0 de 4096` em 5/5
execuções, incluindo com um binário reconstruído do zero só a partir dos
patches versionados (sem depender de nenhuma árvore de trabalho local).

**Ainda não é PASS do triângulo.** O `wrong_pixels=0` determinístico
continua bloqueado por uma causa **diferente e já documentada**: a
variabilidade de `fs_invocations` (186/206/112/0 — cobertura incompleta do
rasterizador, já registrada desde P6.3 como não resolvida). Fora do escopo
deste marco. Classificação: **P6.6 BLOCKER RESOLVED / FOLLOW-UP REQUIRED**.
Compute P5.2 intacto (5/5). Controle stock intacto.

[Detalhe completo, descritor decodificado campo a campo e evidência](../../../quasar/docs/graphics-evidence.md#0o-p66--vkcmdcopyimagetobuffer--leitura-de-imagem-por-descritor-corrigida-2026-09-23) ·
[patch e README](../../../quasar/radv-integration/mesa-26.3-devel/p66-descgfxlevel-fix-20260923)

## Marco anterior (2026-09-23, P6.5): causa da cor errada encontrada e corrigida — cor provada correta, readback ainda bloqueado por causa diferente e já conhecida

**A cor do triângulo Quasar está provada byte a byte idêntica ao stock.**
O P6.4 tinha concluído "`SPI_SHADER_COL_FORMAT` ausente da IB real" — essa
conclusão estava **errada**: o par `(SPI_SHADER_Z_FORMAT=0,
SPI_SHADER_COL_FORMAT=4=FP16_ABGR)` sempre esteve sendo emitido, no endereço
físico remapeado correto (`0x194`/`0x195`). O erro foi de ferramenta:
`decode-pm4.py` resolve nomes de registro sem aplicar o remap Xclipse
Titan/MGFX2, então procurava o nome certo no endereço errado. Confirmado por
um log de diagnóstico ao vivo e por comparação direta com a mesma vizinhança
física na IB stock capturada (byte a byte idêntico).

Com o registro já provado correto, a investigação avançou para o próximo
estado divergente: o **dword de controle da própria instrução EXP** do color
export. Decodificação byte a byte do shader capturado encontrou **cinco bits
reservados** (12, 17, 20, 21, 23 — fora de tudo que o ACO já escreve) que
diferem entre o export de cor stock e o do Quasar/ACO. Isolados um a um no
aparelho: a maioria sem efeito ou prejudicial, mas **bits 20+21 juntos
reproduzem exatamente os valores de pixel do stock** — `ff0000ff`×1152
dentro do triângulo, `000000ff`×2944 fora, byte a byte, determinístico em
5/5 execuções. Promovido a default para todo export de cor no Xclipse 940.

**Correção ao registro do P6.3:** o teste do bit 19 (export de posição)
daquela sessão nunca rodou de verdade — está condicionado a
`ctx.gfx_level >= GFX11`, e este chip reporta `GFX10_3` ao ACO mesmo com
núcleo de shader GFX11. "Sem efeito" era um no-op estrutural, não evidência
de que o bit seja irrelevante.

**Ainda não é PASS.** `QUASAR_DUMP_IMAGE` (leitura direta da imagem via
`vkMapMemory`) confirma cor 100% correta. Mas `framebuffer_readback` (via
`vkCmdCopyImageToBuffer`, que lê a imagem por descritor) continua todo zero
— batendo exatamente com um achado **já documentado antes de todo este
trabalho** (seção 1 do graphics-evidence.md: "ler uma imagem por descritor
retorna zeros neste aparelho"). Mecanismo diferente (leitura de textura, não
export de cor), não investigado nesta sessão — é o próximo bloqueio real.
Compute P5.2 intacto (10/10). Controle stock intacto.

[Detalhe completo, tabela de testes A/B e evidência byte a byte](../../../quasar/docs/graphics-evidence.md#0n-p65--causa-do-bloqueio-de-cor-encontrada-e-corrigida-2026-09-23) ·
[patch e README](../../../quasar/radv-integration/mesa-26.3-devel/p65-colorexp-fix-20260923)

## Marco anterior (2026-09-23, P6.4): escrita de cor isolada a um registro específico — causa exata não fechada

**Não regrediu nada do P6.3.** `fs_invocations=206` continua determinístico
no S926B (5/5 execuções). O P6.4 isolou o bloqueio de cor muito mais
estreito do que estava no fim do P6.3.

Um novo modo de diagnóstico (`QUASAR_DUMP_IMAGE=1`,
`quasar/tools/vk-triangle-offscreen.c`) lê a imagem via mapeamento CPU ao
vivo e mostra: **752 pixels tocados, bounding box `[8,8]-[55,54]`
— exatamente a forma do triângulo — e um único valor uniforme
`ff00ff00` em todos eles.** Não é corrupção nem posição errada; é uma cor
uniformemente errada.

Decodificado o color export do PS (mesmo método do P6.3): **o shader está
matematicamente correto** — `v0` e `v1` contêm os dois pares FP16
empacotados certos para vermelho opaco (R,G em v0; B,A em v1, convenção
AMD padrão de export comprimido). O valor final incorreto é literalmente
`v0` duplicado nos dois pares de canais — o hardware nunca lê `v1`.

A causa aparente é `SPI_SHADER_COL_FORMAT`: computado corretamente como
`FP16_ABGR` (confirmado por log direto), mas **ausente da IB real
capturada** — confirmado por três métodos independentes de busca,
incluindo inspeção binária pacote a pacote. Cinco hipóteses testadas
(RB+, formato GFX11 do `CB_COLOR_INFO`, cache `tracked_regs` — confirmado
vazio via leitura direta —, bypass incondicional em dois formatos de
pacote diferentes) foram descartadas ou revertidas; uma delas travou o
processo de teste (recuperável, aparelho não afetado). A causa exata de
por que a emissão não produz dwords no command stream não foi encontrada
nesta sessão.

[Detalhe completo, tabela byte a byte e os cinco testes A/B](../../../quasar/docs/graphics-evidence.md)

## Marco anterior (2026-09-22, P6.3): rasterizador produz fragmentos pela primeira vez — bloqueio de cor é o restante

**O bloqueio original do P6/P6.2 (`clip_primitives=1 fs_invocations=0` — o
rasterizador de função fixa não gera nenhuma amostra) está resolvido.**
Causa raiz, encontrada por leitura do kernel open-source deste aparelho
(`gfx_v10_0_cp_async_gfx_start()`): o kernel pula inteiramente a emissão de
CLEAR_STATE para **toda a família MGFX** (`adev->family ==
AMDGPU_FAMILY_MGFX` — 530 e 940, não só o 530), então centenas de
registradores de contexto gráfico nunca recebem seus valores de default.
O Quasar já tinha uma tabela para compensar isso
(`radv_xclipse_ctx_init[]`), mas só ativa para o 530 por padrão e vazia —
nunca preenchida nem testada no 940.

Gerada mecanicamente do `clearstate_gfx10.h` do próprio kernel do S926B
(624 registradores, endereços calculados e verificados), uma nova tabela
`radv_xclipse_ctx_init_940[]` foi ligada por padrão para `AC_XCLIPSE_940`.
Resultado A/B limpo e determinístico no aparelho:

```text
knob desligado, 5 execuções: fs_invocations=0,0,0,0,0
knob ligado,    5 execuções: fs_invocations=206,206,206,206,206
```

Não mais o `312` intermitente e não-causal já documentado — resultado
estável, reproduzível, e explica por que aquele `312` acontecia às vezes
(estado de contexto residual variável, dependendo do que ficou de uma
sessão anterior na SRAM do hardware).

**Ainda não é PASS.** Com o rasterizador funcionando, o bloqueio moveu
para escrita de cor: `wrong_pixels=4096`, e com leitura direta da imagem,
`nonzero_bytes=1504 of 16384` — a GPU agora escreve *algo*, mas não o
vermelho esperado; o canal alfa não completa fora do triângulo. Duas
hipóteses testadas nesta sessão antes deste avanço (bit 19 no export de
posição, `VGT_GS_MAX_VERT_OUT`) foram descartadas com evidência limpa —
detalhe completo no link abaixo. Compute P5.2 não foi tocado.

[Detalhe completo, patch, tabela gerada e classificação](../../../quasar/docs/graphics-evidence.md)

## Marco anterior (2026-09-22, P6.3 — antes do avanço de clear-state): EXP decodificado byte a byte; duas hipóteses descartadas; race condition real encontrada

**O triângulo Quasar ainda não passa.** Mas o P6.3 fechou a comparação
byte a byte do EXP do VS/NGG: o **primitive export é idêntico** entre stock
e Quasar/ACO (mesmo dword de controle `f8000941`, mesmo payload de `v0` sem
cálculo do shader). A única diferença de bit em qualquer export é o **bit
19** do export POS0 (stock seta, ACO nunca seta em nenhum caminho de
código) — candidato a campo Xclipse-específico não documentado.

Duas hipóteses foram implementadas, testadas no S926B e **descartadas com
evidência limpa**: o bit 19 (opt-in via `RADV_XCLIPSE_POSEXP_BIT19`, três
execuções idênticas) e `VGT_GS_MAX_VERT_OUT` para o caminho VS-as-NGG
(nunca emitido pelo RADV, gated a `AC_XCLIPSE_940`, valor real 64 — não 1
como o stock, indicando que o registro é irrelevante para NGG no hardware
real).

**Achado mais importante:** uma sessão anterior não documentada tinha
deixado ~15 mudanças de registrador sem commit e ~30 binários de teste no
aparelho. Testados em dois lotes completos: `fs_invocations=312` aparece
de forma **reprodutível mas não determinística** — 24/30 binários num lote,
2/28 no lote seguinte com a mesma sequência exata, e o mesmo binário isolado
repetido 4x deu 0 nas quatro. **É uma race condition real no caminho
gráfico, não uma propriedade de nenhuma configuração testada.** Isso refina
(não resolve) a observação "NOT PROVEN" do P6.2. A pista não explorada mais
promissora agora é sincronização/timing entre o export de posição e o
disparo do rasterizador, não mais registrador estático.

Trabalho recuperado e versionado (mesma lição do P6.2: cache local não é
controle de versão) em
[`quasar/radv-integration/mesa-26.3-devel/p63-in-progress-20260922/`](../../../quasar/radv-integration/mesa-26.3-devel/p63-in-progress-20260922).
Compute P5.2 não foi tocado.

[Detalhe completo, decodificação do EXP e classificação](../../../quasar/docs/graphics-evidence.md#0l-p63--exp-byte-a-byte-duas-hipóteses-testadas-e-descartadas-e-uma-race-condition-real-2026-09-22)

## Marco anterior (2026-09-22, P6.2): captura stock fechada; triângulo Quasar ainda não passa

**O controle Samsung agora é diretamente comparável e passa.** O mesmo
harness, SPIR-V, vertex buffer, render pass, queries e readback executados por
`libvulkan.so`/`vulkan.samsung.so` no S926B produzem 1152 pixels vermelhos,
2944 pretos, `wrong_pixels=0`, guardas intactas e
`fs_invocations=1152`. Portanto aparelho, shaders, geometria e teste estão
bons.

Um interposer Android por `LD_PRELOAD` capturou, sem root, os cinco IBs do
driver stock e os BOs de shader. O último BO contém VS/NGG stock em `+0x000` e
PS em `+0x200`. A diferença estrutural mais forte é que o stock usa primitive
export direto, sem LDS, enquanto o ACO/Quasar usa o lowering NGG genérico com
LDS e outra ABI de user SGPRs. Copiar o binário stock não é válido porque a ABI
de descritores/user data também é diferente.

O build experimental igualou ao stock, no endereço físico, quatro estados
importantes: `VGT_SHADER_STAGES_EN=0x06412010`,
`VGT_GS_ONCHIP_CNTL=0x10020040`, `VGT_GS_INSTANCE_CNT=0` e a palavra de
swizzle de cor `0x0105c000` (`4KB_R_X`, sem FMASK/CMASK). Ainda assim, seis
repetições terminaram em `clip_primitives=1 fs_invocations=0` e zero pixels.
Uma execução isolada mostrou `fs_invocations=312`, ainda com zero pixels, e
não se repetiu; está registrada como **NOT PROVEN**, não como progresso.

Os deltas especulativos do Mesa não foram promovidos ao patch reproduzível.
Foram versionados apenas os instrumentos de diagnóstico e a documentação. O
compute P5.2 não foi alterado e permanece `PROVEN`.

[Relatório P6.2, hashes, PM4, shaders e classificação](../../../data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/RESULTS.md) ·
[tabela técnica detalhada](../../../quasar/docs/graphics-evidence.md)

## Marco anterior (2026-09-21/22, P6 graphics): triângulo isolado ao rasterizador; Magellan criado

**Ainda não renderiza.** Mas o alvo do bug mudou de lugar duas vezes nesta
sessão, cada vez por medição, não suposição — e o achado final isola o
defeito numa fatia bem mais estreita do que qualquer hipótese anterior.

**Descoberta 1 — não é o acesso a imagem.** Ler uma imagem por descritor
retorna zeros neste aparelho, com o RADV/ACO padrão (sem nenhum código do
Quasar envolvido). Real e medido, mas depois isolado como **não** sendo o
bloqueio do triângulo.

**Descoberta 2 — `VK_QUERY_PIPELINE_STATISTIC_CLIPPING_PRIMITIVES_BIT` isola o
ponto exato.** Com o ACO, no S926B:

```
ia_vertices=3 vs_invocations=3 clip_invocations=1 clip_primitives=1 fs_invocations=0
```

O clipper produz uma primitiva de saída para a uma que recebeu — a geometria
sai válida e intacta do NGG/clipper. O defeito fica isolado a uma fatia
única: entre a saída do clipper e a invocação do fragment shader, ou seja, o
**rasterizador de função fixa não gera nenhuma amostra** para uma primitiva
que tudo a montante confirma correta.

**Confirmado num segundo aparelho físico.** Um SM-S721B (mesmo SoC exato,
`ro.hardware=s5e9945`, Exynos 2400/Xclipse 940) rodou o mesmo `icd.so` via um
pacote de coleta Termux/root e reproduziu a assinatura idêntica. Descarta
definitivamente peça defeituosa: é sistêmico no RADV/ACO para este chip.

**Testado e descartado, sem efeito em nenhum caso:**
`RADV_XCLIPSE_HAS_CLEARSTATE=0`, `RADV_XCLIPSE_TEXIT256=1`,
`RADV_XCLIPSE_DESCGFX=10/11`, `RADV_DEBUG=nonggc`,
`RADV_DEBUG=nodcc`/`nofastclears`, `RADV_XCLIPSE_THDS=256`,
`RADV_XCLIPSE_PRIMAMP=4`, `RADV_XCLIPSE_GSICNT`, `RADV_XCLIPSE_GSOUTPRIM`.

**Incidente sério, corrigido: 284 linhas do overlay existiam só numa pasta de
cache local, nunca commitadas.** O `icd.so` usado como baseline comprovado de
compute+graphics não correspondia ao patch então commitado. Faltava: o gate
que arma o remap de registradores diretamente para o 940 (`RADV_XCLIPSE_MGFX2`,
justificado por evidência real do kernel vendor — MGFX1 e MGFX2 compartilham
3740/3740 offsets de registrador, não é extrapolação entre chips), o layout de
viewport intercalado estilo GFX12 quando o remap está ativo, um caminho de
emissão registrador-a-registrador para `CB_COLOR0_*`, e dois workarounds
940-específicos de `SPI_PS_INPUT_*`. Recuperado de
`%TEMP%/quasar-external-refs/` e commitado de volta (ver
[quasar/radv-integration/mesa-26.3-devel/recovered-20260922/](../../../quasar/radv-integration/mesa-26.3-devel/recovered-20260922)).
Isso não abre caminho novo: prova que já tínhamos testado (sem saber) viewport
intercalado + `CB_COLOR` registrador-a-registrador + os workarounds juntos, e o
rasterizador ainda não gera amostra nenhuma.

**Nomenclatura própria do projeto criada:** Magellan (Xclipse 940, antes
"Mariner"), Titan (530) e Voyager (920) com `deviceName` do Vulkan corrigido
para mostrar o nome certo — puramente textual, sem tocar em `info->family` nem
em nenhum comportamento testado. Identidades reservadas (sem detecção real,
por não haver `chip_rev`/`ro.soc.model` medido) para Ariel (540), Triton (550),
Galileo (950) e Juno (960), agrupadas nos caminhos existentes de 530/940 em vez
de ganhar um caminho cada. Detalhe completo em
[quasar/docs/xclipse-naming.md](../../../quasar/docs/xclipse-naming.md).

Compute não regrediu em nenhum passo: matriz P6 e ALU básica seguem `PASS`
idênticos entre o ICD comprovado e o reconstruído. Detalhe completo, com toda
a cadeia de medição, em
[quasar/docs/graphics-evidence.md](../../../quasar/docs/graphics-evidence.md).

**Limite daquela sessão, superado em P6.2:** isolar mais exigia ler os
`PA_SC_*`/`PA_CL_VPORT_*` que o hardware efetivamente recebeu (dump de IB) ou
capturar o mesmo draw pelo driver vendor da Samsung. O interposer DRM descrito
no marco atual conseguiu ambos sem root; esta observação fica preservada como
histórico, não como bloqueio vigente.

## Marco anterior (2026-09-20): constantes varridas, CFG achatado aceito

**Uma correção de avaliação, registrada primeiro.** A conclusão anterior de que
"CFG bloqueia a maior parte de código real" estava pessimista demais. O NIR do
RADV **achata `if`/`else` em `bcsel` e desenrola laços de contagem constante**
antes do Quasar ver o shader, então essas formas chegam como um bloco só e
passam. Isso foi medido, não presumido.

**PROVADO NO S926B:** `if`/`else` (11 instr, 5 VGPRs), `if` aninhado com dois
`bcsel` (15 instr, 6 VGPRs) e laço de contagem constante desenrolado (10 instr)
— todos com controle ACO do mesmo SPIR-V no mesmo ICD e saída idêntica.

**Constantes do add varridas.** O domínio era `{1}` mais `{2}` sobre load no
byte 0, com as duas restrições acopladas por acidente. Varredura ACO neste
aparelho (k = 0..100): `1..64` no campo inline `0x80+k` — exatamente o word que
o encoder já emitia — e `≥65` na forma de duas palavras (`src0=255` + literal).
16 constantes executadas batendo com ACO; `0` dobrado como identidade. O
acoplamento com o offset do acesso caiu.

**Bug encontrado pelo `if` aninhado:** `v_cmp_lt_u32` escreve VCC, que é um
único registrador de wave, e o NIR agendava os dois compares antes de qualquer
uso. Corrigido emitindo o compare preguiçosamente, no ponto do consumidor, de
modo que cada live range de VCC tem uma instrução. Falhava fechado antes da
correção (`-ENOTSUP`), nunca com resultado errado.

Matriz `pass=35 unsupported=2 fail=0` (era 16). Regressão P5 intacta
`pass=9 unsupported=3 fail=0`, seis suítes host passando.

[Relatório](../../../data/devices/SM-S926B/2026-09-20-p52-constants-cfg/RESULTS.md) ·
**[matriz consolidada](../../../quasar/docs/compute-matrix.md)**

**Resta UNSUPPORTED, agora com o motivo exato em vez de "CFG":** store
condicional (precisa de máscara de execução — encoding a medir, o allocator não
muda) e laço de contagem variável (precisa de branch para trás e live range
sobre grafo — esse exige reescrever a análise de tempo de vida).

## Marco anterior (2026-09-20, P5.2): 10 VGPRs no aparelho e matriz consolidada

**PROVADO NO S926B:** `vk_live8.comp` mantém oito valores independentes vivos
ao mesmo tempo — 22 instruções XIR, 20 valores virtuais, **`num_vgprs=10`**
derivado, `exec_size=156`, 64/64 corretos, saída idêntica à do ACO no mesmo
ICD. **`RSRC1` passou a `0x002c0002`**: o campo `VGPRS` saiu de 0 para 2
(`(10−1)/4`), fechando o laço da derivação de `ac_shader_config` — o número que
o allocator escolheu chegou ao registrador de lançamento e o hardware executou.

Levantar o budget de instruções de 12 para 40 expôs um bug que o budget pequeno
tornava impossível: `finish()` escreve metadata em words fixas 80..83, e código
que alcançasse a word 80 seria sobrescrito **em silêncio**. O guard existente
checava contra o BO de 64 KiB e não cobria isso; agora recusa com motivo.

Matriz `pass=16 unsupported=0 fail=0`, regressão P5 `pass=9 unsupported=3
fail=0`, seis suítes host passando.

[Relatório](../../../data/devices/SM-S926B/2026-09-20-p52-pressure/RESULTS.md) ·
**[matriz consolidada](../../../quasar/docs/compute-matrix.md)**.

**Avaliação honesta:** o compute deixou de ser o bloqueador para shaders
escalares lineares e **continua** sendo o bloqueador para qualquer shader com
controle de fluxo. CFG é UNSUPPORTED e é o maior item isolado — não é só
`if`/`loop`, é o allocator passar de live range linear para live range sobre
grafo. LDS/barriers/atomics/images/samplers/64-bit/vectors seguem NOT TESTED.

## Marco anterior (2026-09-20, P5 fechado): compute pronto para iniciar Graphics

**Compute básico está consolidado no SM-S926B.** A matriz atual tem 15 casos
Quasar, todos executados com controle ACO do mesmo SPIR-V no mesmo ICD:
`p6_device_matrix pass=15 unsupported=0 fail=0`. A regressão P5 completa segue
`pass=9 unsupported=3 fail=0`.

Além das nove operações VOP2, agora estão **PROVADOS NO S926B** `not` VOP1,
compare unsigned `<` VOPC, conversão booleana e select `v_cndmask_b32` com
VCC. O teste de compare alterna lanes verdadeiras e falsas. O backend também
preserva bindings esparsos — `{0,2}` usa de fato o slot 2 — e inclui `.alu` e
`.src2` no digest estrutural.

`TGID.x` foi medido em `s3` pelo ACO e implementado sob o ABI exato de três
user SGPRs. Um grid real de 8 workgroups de 64 lanes gravou `1..8`, com
`RSRC2=0x00000086`, `wrong=0`, `guard_violations=0` e saída idêntica ao ACO.

O fechamento não mascara o restante: UBO, CFG/branch/phi/loop, TGID.y/z,
LDS/barriers, atomics, images e samplers permanecem **UNSUPPORTED no backend**
(capacidade do hardware não testada); wave32 e spill também. Isso satisfaz o
critério do P5 de implementar ou classificar honestamente e evita prolongar
compute antes do primeiro triângulo.

[Relatório final, matriz, logs e hashes](../../../data/devices/SM-S926B/2026-09-20-p5-final-01/RESULTS.md)

## Marco anterior (2026-09-20, P6b): ALU inteira com encoding medido no aparelho

**Nove operações inteiras executam no S926B**, cada uma com controle ACO do
mesmo SPIR-V no mesmo ICD e saída idêntica: `sub`, `and`, `or`, `xor`, `min`,
`max`, `shl`, `lshr`, `ashr`. Nenhum opcode foi inferido de AMD discreta ou do
Xclipse 920 — cada um foi lido de um binário ACO compilado **neste aparelho**
com `RADV_QUASAR_DUMP_ACO=1`, um shader por operação.

Dois detalhes que a medição revelou: os shifts são as formas **reversas**
(`v_lshlrev_b32` põe o shift em `src0`), e `v_lshrrev_b32 = 0x19` bate com o
opcode que a extração de IDs empacotados já executava — validação cruzada de
que os campos estão sendo lidos certo. O NIR também não emite `isub`: `a - b`
chega como `iadd(a, ineg(b))`, e o frontend funde o par no mesmo
`v_sub_nc_u32` que o ACO emite.

Matriz: `p6_device_matrix pass=11 unsupported=0 fail=0`. Sem regressão:
`abi_device_matrix pass=9 unsupported=3 fail=0`.

[Relatório ALU](../../../data/devices/SM-S926B/2026-09-20-p6-02-alu/RESULTS.md)

**Decodificado mas NÃO implementado:** `not` (VOP1 `0x37`), `mul` (VOP3
`0x32c`), e `compare`+`select` (VOPC `0x49` + VOP2 `0x01`). São formas de
instrução novas, não mais um opcode no mesmo slot.

## Marco anterior (2026-09-20, P6): o backend deixou de ter forma fixa

**O diagnóstico que mudou o plano.** O alocador de registradores entregue no
P5 estava correto e tinha teste de host, mas era **inalcançável na prática**:
frontend e encoder eram ambos pipelines de forma fixa. O frontend percorria o
NIR só para gravar fatos em `bool have_load, have_store, have_add` e remontava
um programa fixo no fim; o encoder achatava tudo em um `struct plan` com um
slot por papel, sob a gramática `source [SCALE] [LOAD_SSBO] [ADD] STORE_SSBO
END`. Nenhum shader conseguia entregar ao allocator mais que um punhado de
valores. O próximo passo não era "adicionar opcodes de ALU": era tornar os
dois estágios sequenciais.

Os dois agora emitem instrução a instrução, e as esperas passaram a ser
derivadas — `s_waitcnt lgkmcnt(0)` antes do primeiro acesso a buffer,
`s_waitcnt vmcnt(0)` antes da primeira leitura de um valor ainda em voo — em
vez de colocadas à mão.

**PROVADO NO S926B:**

| Kernel | XIR | VGPRs | SGPRs | Recursos | Resultado |
| --- | --- | ---: | ---: | ---: | --- |
| `C[i] = A[i] + B[i] + 1` | 8 instr, 6 valores, 2 loads, 2 adds | 3 | 12 | 3 | 64/64 |
| `C[i] = 2A[i] + 2B[i] + 1` | 10 instr, 8 valores, 2 loads, 4 adds | 4 | 12 | 3 | 64/64 |

`wrong=0 guard_violations=0`, `program_installed=1`, `aco_compiled=0`. O ACO
compilou o mesmo SPIR-V no mesmo ICD e produziu saída idêntica palavra por
palavra; a matriz falha o caso se as duas divergirem. Primeira execução de
`v_add_nc_u32` com dois VGPRs distintos e do slot 2 de descriptor (`s[8:11]`).

Sem regressão: a matriz P5 segue `pass=9 unsupported=3 fail=0` com `exec_size`
e `RSRC3` idênticos, ou seja os programas provados continuam byte a byte os
mesmos apesar da reescrita do encoder.

[Relatório e evidências](../../../data/devices/SM-S926B/2026-09-20-p6-01/RESULTS.md) ·
[tabela de aceitação do NIR](../../../quasar/docs/nir-acceptance.md).

**NOT TESTED** (não executado, e nada indica que o hardware não faça): ALU
além de add, constantes fora de `{1,2}`, 64 bits, vetores, conversões, UBO,
descriptor indexing, LDS, barriers, atomics, images, samplers, slot 3.

**UNSUPPORTED** (limite com motivo concreto): controle de fluxo — o XIR não
tem branch nem phi e o allocator calcula live range sobre índice linear;
workgroup IDs e grids multi-workgroup — não foi medido em qual SGPR o id
chega; Z de workgroup; Y fora de `8×8`; wave32; spill.

**Próximo gargalo real:** encoding de ALU medido neste aparelho, um opcode por
vez. A estrutura já carrega lista de instruções arbitrária — `live4` provou
com 4 VGPRs e 10 instruções.

## Marco anterior (2026-09-20, P5): Mesa 26.3.0-devel + alocador de registradores

**A base do RADV mudou e o backend deixou de depender do papel fixo de `v1`.**

- **Mesa 26.3.0**: o upstream ainda não publicou a tag 26.3.0; a base adotada é
  o snapshot oficial `26.3.0-devel` em `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`
  (2026-09-19), com o delta Xclipse+Quasar materializado como um patch
  reproduzível de 88 arquivos
  ([README do port](../../../quasar/radv-integration/mesa-26.3-devel/README.md)). O ICD
  foi reconstruído em worktree limpo a partir desse commit e **validado no
  S926B**: matriz classificada `pass=9 unsupported=3 fail=0`, controle ACO
  passando no mesmo ICD e as duas direções da contaminação de cache medidas
  ([relatório](../../../data/devices/SM-S926B/2026-09-20-radv263-clean-icd-01/RESULTS.md)).
- **Alocador de registradores (Tarefas 5–6)**: o emissor tem alocação
  virtual→VGPR com lifetimes, reuso, reserva explícita de registradores
  especiais e recusa nomeada (`spill=UNSUPPORTED`); o papel estrutural
  `v1=address` foi removido. Testes host:
  `xirp_ra_unit=PASS positives=8 negatives=2 spill=UNSUPPORTED address_fixed_v1=0`.
- **8×8×1 no aparelho**: o Xclipse 940 entrega os IDs locais X/Y empacotados
  em `v0` com `TIDIG_COMP_CNT=1` (`RSRC2=0x00000806`); o emissor extrai X e Y
  com os opcodes lidos do binário ACO executado nesta mesma peça —
  `lshr 10`, `and 7`, `lshl_add` — e o caso passou com `config=derived
  num_vgprs=2`, 64/64 corretos, guardas intactas. Era UNSUPPORTED na rodada
  da manhã.
- **Mudança ACO 26.2.1 → 26.3.0 registrada**: o `RSRC1` do ACO perdeu o bit 30
  (`MEM_ORDERED`) — a 26.2.1 setava incondicionalmente para GFX10.x; a 26.3.0
  usa `config->mem_ordered` do compilador, e o ACO simples fica com 0. Medido
  no aparelho: ACO com `rsrc1=0x002c0001`, 64/64 corretos. Nenhum impacto no
  caminho Quasar, que sempre lançou `MEM_ORDERED=0`.
- **Classificação vigente (P5):**
  - **PROVADO NO S926B (ICD 26.3, worktree limpo):** matriz
    `pass=9 unsupported=3 fail=0` — blocos 1/32/64/128/256/512/1024 em X,
    `8×8×1` com IDs X/Y empacotados; três recusas wave-size deliberadas com
    motivo nomeado; cache sem contaminação nas duas direções; ACO intacto no
    mesmo ICD; configuração derivada (`config=derived num_vgprs=2`).
  - **PROVADO SÓ HOST:** alocador de registradores (8/2 com spill
    UNSUPPORTED e `address_fixed_v1=0`); config 78/24 com
    `launched_config_reproduced=1`; XIR 26/16, ISA 32/13, XIR multi 24/55
    com golden intacto; build Mesa 26.3 de verificação 832/832 em worktree
    limpo.
  - **UNSUPPORTED / NÃO PROVADO:** extensão em Z (`TIDIG_COMP_CNT=2`), Y e Z
    separados, grids com mais de um workgroup (workgroup ID), wave32, UBOs,
    offsets dinâmicos, arrays de descriptors, LDS, scratch, barriers,
    atomics, controle de fluxo, imagens, graphics, WSI, CTS.

**Próximo gargalo real:** o emissor ainda só produz `load + iadd imediato +
store`; a generalização de ALU (Tarefa 8), múltiplos valores vivos em kernel
real (Tarefa 9) e recursos/CFG (Tarefas 10–12) vêm em seguida. Workgroup ID
para grids multi-workgroup depende de `TIDIG_COMP_CNT`/`TGID_*_EN` lidos pelo
emissor.

## Marco anterior — config/ABI/workgroup/cache (2026-09-20, base Mesa 26.2.1)

**Atual (2026-09-20, com ADB): a configuração de lançamento deixou de ser fixa.**

`ac_shader_config` é derivado do programa emitido, do layout que o passe de
argumentos do RADV publica e de constantes de perfil nomeadas do Xclipse 940.
A prova de que é derivação, e não a mesma constante reescrita, é que shaders
diferentes produzem configurações diferentes e executam:

| Bloco | `num_vgprs` | `exec_size` | `RSRC3` | Resultado |
| --- | ---: | ---: | --- | --- |
| `1×1×1` | 1 | 64 | `0x80000020` | 1/1 correto |
| `64×1×1` | 2 | 72 | `0x80000030` | 64/64 correto |

`0x80000030` nunca foi opaco: sob o layout **GFX11** de `COMPUTE_PGM_RSRC3` é
`INST_PREF_SIZE=3` mais `IMAGE_OP=1`, e o 3 é exatamente
`DIV_ROUND_UP(align(72 + 3·64, 128), 128)` — a fórmula do próprio RADV com
`instr_prefetch_distance=3`. Só o bit 31 é específico da peça.

`radv_postprocess_binary_config()` **nunca rodava** no binário Quasar: é
chamada dentro de `radv_shader_nir_to_asm()`, que o install ignora. Era por
isso que as três palavras fixas chegavam intactas ao hardware. Ela continua
sem ser usada, e por um motivo medido: a instrumentação de cache mostrou o
binário ACO desta mesma peça com `rsrc1=0x402c0001` (`MEM_ORDERED=1`) e
`rsrc3=0x00000000`, porque a função chaveia em `gfx_level` e o 940 é
classificado como GFX10_3.

Matriz no aparelho: `pass=8 unsupported=4 fail=0`. Workgroups
`1, 32, 64, 128, 256, 512, 1024 × 1 × 1` executaram com `wrong=0
guard_violations=0`. `8×8×1` e wave32 falham fechado com motivo nomeado. Duas
conclusões que a matriz obriga a separar: wave size e workgroup size são
coisas diferentes (o mesmo bloco de 32 falha sob wave32 e passa sob wave64, e
um bloco de 64 falha quando wave32 é pedido), e `v0` carrega o índice relativo
ao workgroup em todas as waves, não o índice dentro da wave — `1024×1×1` são
16 waves de 64 lanes e todas as 1024 acertam.

O cache voltou a ficar ativo em modo install: a identidade do backend (modo,
`SGPU_ABI_VERSION`, `SGPU_CODEGEN_VERSION`, digest do perfil) entra no hash do
pipeline. As duas direções da contaminação foram **medidas**, com o binário
devolvido identificado no log pela primeira palavra executável: uma entrada
ACO não satisfaz uma busca Quasar, uma entrada Quasar não satisfaz uma busca
ACO, e shaders diferentes não compartilham entrada.
[Relatório, logs e manifest](../../../data/devices/SM-S926B/2026-09-20-radv-quasar-abi-01/RESULTS.md) ·
[contrato ABI, bit a bit](../../../quasar/docs/radv-quasar-abi.md).

**Classificação naquele marco (base Mesa 26.2.1):**

- **PROVADO NO S926B:** configuração derivada reproduzindo as palavras
  lançadas; duas configurações distintas para shaders distintos; workgroups de
  1 a 1024 invocações em X; fail-closed para Y/Z e wave32 com motivo nomeado;
  cache sem contaminação nas duas direções; ACO intacto no mesmo ICD;
  regressões SGPU 14/14, 15/15, 23/23, 10/10, 11/11.
- **PROVADO SÓ HOST:** build 846/846; `config 72/26` com
  `launched_config_reproduced=1`; XIR 26/16, ISA 32/13, XIR multi 24/55 com
  golden intacto; verificação de tipos do overlay 142 linhas extraídas.
- **NÃO PROVADO:** que `MEM_ORDERED=0` e `IMAGE_OP=1` sejam *necessários* — o
  ACO roda o mesmo shader com o oposto e também acerta. São o que o Quasar
  lançou, nada além disso.
- **NÃO PROVADO / UNSUPPORTED:** Y/Z, grids com mais de um workgroup, wave32,
  UBOs, offsets dinâmicos, arrays de descriptors, LDS, scratch, barriers,
  atomics, controle de fluxo, imagens, graphics, WSI, CTS.

**Próximo gargalo daquele marco: alocação de registradores no emissor.** A janela é de
dois VGPRs e `v1` é o registrador de endereço. É literalmente isso que impede
workgroups em Y/Z — `TIDIG_COMP_CNT > 0` faria o hardware pré-carregar
`v1`/`v2` com os thread ids — e é onde ALU genérico, recursos e CFG vão bater.
Registradores antes de `sub`/`mul`. *(Resolvido no marco atual: alocador
implementado, `v1` fixo removido e `8×8×1` executando.)*

## Marco anterior — primeira instalação (2026-09-19)

**RADV instala e executa código Quasar.**
O primeiro caminho compute está fechado de ponta a ponta:

`Vulkan app → RADV → NIR explicit-IO → Quasar XIR/emitter →
radv_shader_binary_legacy/ac_shader_config → upload RADV/COMPUTE_PGM_* →
Xclipse 940`.

O teste exato `B[id] = A[id] + 1`, com dois SSBOs e 64 lanes, registrou
`vkCreateComputePipelines=VK_SUCCESS`, digest Quasar
`0x712c88d204ca0b4a`, `program_installed=1`, `aco_compiled=0`,
`vkQueueSubmit=VK_SUCCESS`, `vkQueueWaitIdle=VK_SUCCESS`, 64/64 resultados
corretos e zero violações de guarda. O ICD final foi recompilado da árvore
atual, conferido por SHA-256 no aparelho e passou duas vezes. Um shader fora do
subconjunto falhou fechado (`-ENOTSUP`, sem fallback ACO); sem a opção Quasar,
o caminho ACO normal continua passando.

O instalador é opt-in por `RADV_QUASAR_INSTALL=1`. Não há VA de shader
hardcoded; a VA vem do upload do RADV. Naquele marco o gate era uma comparação
literal com o primeiro kernel — três user SGPRs, set 0 em `s2`, wave64, bloco
64×1×1 — e `RSRC1/2/3` eram o perfil fixo capturado. Ambos foram substituídos
por derivação em 2026-09-20; o que segue abaixo preserva o estado como era
descrito então.
[Relatório, logs e manifest](../../../data/devices/SM-S926B/2026-09-19-radv-quasar-install-01/RESULTS.md).

**Classificação naquele marco:**

- **PROVADO NO S926B:** cadeia Vulkan/RADV/Quasar acima, dois SSBOs, 64 lanes,
  queue completion/readback/guards; regressões XIR 14/14, dois SSBOs 15/15,
  dispatch 11/11, literal 10/10, endereço 23/23 e rebind de recurso.
- **PROVADO SÓ HOST:** build Mesa/RADV limpo 845/845; XIR 26/16, ISA 32/13,
  XIR multi 24/55, testes de perfil/layout, ELF e construtor NIR.
- **INFERÊNCIA:** percentuais de cobertura e extrapolação para outras formas
  compute; sem alegar equivalência integral 920↔940.
- **NÃO PROVADO:** shader compute genérico, outros ABIs/workgroups/operações,
  imagens/texturas, graphics, WSI, apresentação e CTS amplo.

**Etapa anterior (2026-09-19): o compilador Quasar aceita o NIR do RADV.**
O bloqueio da forma explicit-io foi fechado em shadow, ainda com
`program_installed=0`; esse snapshot foi superado pelo resultado acima.
[Relatório histórico](../../../data/devices/SM-S926B/2026-09-19-radv-quasar-nir-01/RESULTS.md).

**Etapa anterior (2026-09-19): RADV executa Vulkan Compute no Xclipse 940.**
Um ICD construído do tree auditado, mais um perfil 940 explícito
(`quasar/radv-integration/0002-quasar-940-profile.patch`), enumera o aparelho
e cria device de compute; uma aplicação Vulkan real rodou `B[id] = A[id] + 1`
com dois SSBOs e 64 lanes via `vkCreateComputePipelines`/`vkCmdDispatch`/
`vkQueueSubmit`, com readback correto e guards intactos nos dois buffers.
**O compilador nesse caminho foi o ACO, não o Quasar.** O seam Quasar é
alcançado em runtime por um `vkCreateComputePipelines` real e recusa
fail-closed: `sgpu_nir_lower` só entende NIR em forma deref, e o RADV já
aplicou `nir_lower_explicit_io` antes do hook. Esse é o próximo bloqueio.
Divergência que travava a enumeração: o 940 reporta `external_rev`
`0x02600200` (palavra inteira), fora de `AMDGPU_VANGOGH_RANGE` 0x01..0xFF que
o 920 (0x80) e o 530 (0x0A) satisfazem.
[Relatório](../../../data/devices/SM-S926B/2026-09-19-radv-quasar-icd-01/RESULTS.md) ·
[auditoria/perfil](../../../data/devices/SM-S926B/2026-09-19-radv-icd-probe-01/RESULTS.md).

**Etapa anterior (2026-09-19):** aritmética de endereço fechada no S926B —
23/23, usando só `v_add_nc_u32` com operando VGPR, sem inventar shift.
`B[local_id] = A[local_id] + 1` executa com cada lane escrevendo seu próprio
slot, até 64 lanes, com valores de entrada distintos por lane e recurso de
leitura intacto. Isso também encerra a inferência anterior: `v0` é o índice de
invocação local **de cada lane**, medido slot a slot, não só da lane vencedora.
[Relatório](../../../data/devices/SM-S926B/2026-09-19-address-01/RESULTS.md).

**Etapa anterior (2026-09-19):** gate de dois SSBOs independentes fechado no
S926B. Quatro BOs distintos, tabela de descriptors com um slot por binding,
shader lendo binding 0 e escrevendo binding 1 sem nomear BO ou VA. 15/15 com
rebind de qualquer slot sem recriar a sessão. O encoder deixou de ser template
e passou a emitir campo a campo, mantendo o caso de recurso único byte-idêntico
(14/14 no aparelho, digests iguais). Também comprovados: geometria de dispatch
e valor por lane (11/11) e materialização de literal (10/10), esta última
fechando o blocker "CONST sem LOAD". Host: 26/16, 32/13, 19/38.
Relatórios: [dois SSBOs](../../../data/devices/SM-S926B/2026-09-19-two-ssbo-01/RESULTS.md) ·
[XIR/ISA na GPU](../../../data/devices/SM-S926B/2026-09-19-xirp-gpu-01/RESULTS.md) ·
[dispatch](../../../data/devices/SM-S926B/2026-09-19-dispatch-01/RESULTS.md) ·
[literal](../../../data/devices/SM-S926B/2026-09-19-const-01/RESULTS.md).
Decode da ISA: [isa/xclipse-940-decode.md](../../../isa/xclipse-940-decode.md) — as
capturas são GFX11 no shader core sobre command processor GFX10_3, o mesmo
arranjo que o tree do 920 declara para si.

**Snapshot anterior, 2026-09-19 — fronteira RADV/NIR:** Quasar passou a aceitar um
`nir_shader` pertencente ao chamador, sem reparsing nem transferência de
ownership. O unitário host confirmou duas construções a partir do mesmo NIR e
bytes idênticos; o binário Android final repetiu no SM-S926B o rebind de BO de
dados/descritor/BO-list com três CS/WAIT, readbacks corretos, guards e estados
limpos. Isto prepara o hook de `radv_pipeline_compute`, mas nenhum objeto RADV
ou chamada Vulkan participou: RADV/Vulkan Compute continuam não provados.
Em paralelo, naquele snapshot, o fork Jim/Mesa 26.2.1 compilou 839/839 para
Android/aarch64 com NDK r29 e produziu um ICD ELF válido; ainda era somente
host. Um segundo build ligou lowering/XIR/emitter ao hook shadow e passou
843/843. A promoção então pendente foi concluída pelo marco no topo deste
documento, usando o winsys RADV existente.
Esse estado foi superado pela instalação RADV/Quasar registrada no topo.
Separadamente, a função de bridge usada pelo hook gerou bytes idênticos ao
pipeline e esses bytes passaram três CS/WAIT no S926B; isso prova a função
Quasar, não uma chamada RADV runtime.
[Relatório de 22 itens](../../../data/devices/SM-S926B/2026-09-19-radv-integration-01/RESULTS.md) ·
[logs GPU](../../../data/devices/SM-S926B/2026-09-19-radv-nir-seam-gpu-02/run.log) ·
[bridge GPU](../../../data/devices/SM-S926B/2026-09-19-radv-shadow-bridge-gpu-01/RESULTS.md) ·
[estado técnico](../../../docs/current-status.md).

**Mais recente, 2026-09-19:** rebind isolado de recurso passou no SM-S926B,
sem retry: após uma fence, o BO SSBO mudou de handle/VA, o descritor foi
reapontado e o BO-list reconstruído, preservando contexto, IB, shader e BO de
descritor. Dois dispatches Mesa NIR e o controle passaram com fences, guards e
estados limpos; a tentativa pré-fence foi recusada antes de ioctl. A auditoria
externa classificou o fork do Jim como oráculo arquitetural 920, não base 940,
e os perfis GPUInfo como wrappers Windows. Próximo: dois bindings SSBO.
[GPU](../../../data/devices/SM-S926B/2026-09-19-nir-resource-rebind-gpu-01/RESULTS.md) ·
[Referências externas](../../../data/devices/SM-S926B/2026-09-19-external-audit-01/RESULTS.md).

**Etapa anterior, 2026-09-19:** dois módulos SPIR-V distintos passaram por Mesa
NIR/XIR e foram executados na mesma sessão: SSBO[0]+1, rebind pós-fence para
SSBO[0]+2, novo dispatch e controle. Rebind pré-fence foi recusado antes de
ioctl. Mesmos contexto/BO_LIST/BOs, três CS/WAIT, guards e estados limpos, sem
retry. Próximo: troca de descriptor/BO de dados compatível, isolada do programa.
[Relatório](../../../data/devices/SM-S926B/2026-09-19-nir-rebind-gpu-01/RESULTS.md).

**2026-09-19:** rebind restrito comprovado no SM-S926B: na mesma sessão e após
fence, o programa SSBO[0]+1 foi trocado por SSBO[0]+2, preservando
contexto/BO_LIST/BO de dados. Três CS/WAIT, readbacks +1/+2, controle sem
dispatch, guards e estados passaram; sem retry. A auditoria externa também
encontrou problemas que impedem usar o fork RADV como base direta e mostrou que
a suíte histórica não é reproduzível num clone limpo (bins ausentes e hashes
CRLF/LF). O gate seguinte com dois pipelines SPIR-V/NIR também passou.
[GPU](../../../data/devices/SM-S926B/2026-09-19-session-rebind-gpu-01/RESULTS.md) ·
[Auditoria/host](../../../data/devices/SM-S926B/2026-09-19-session-rebind-host-01/RESULTS.md).

> Entradas abaixo são marcos históricos na ordem em que foram registradas;
> ocorrências antigas de “Atual” não substituem o bloco mais recente acima.

**Etapa anterior (offline, sem ADB):** slice composicional ISA/XIR fecha no host —
`xir_prog_unit=PASS 26/16` e `isa_unit=PASS 32/13` com equivalência golden,
encoder fail-closed, `sgpu_isa.c` + `isa/xclipse-isa.xml` novos; remotos
sincronizados (mxxme, gpuinfo 51865 wrapper, docs Mesa) e mapa 920↔940
estático. GPU pendente de revalidação no S926B.
[Relatório](../../../data/devices/SM-S926B/2026-09-19-isa-xir-01/RESULTS.md).

**Etapa anterior:** NIR conectado à sessão persistente. Acumulação SSBO[16] += 1 com
pipeline CPU destruído antes do CS; 49 submits, 88 host, 174 auditorias.
Próximo: trocar programa compatível sem recriar o BO de dados.
[Relatório](../../../data/devices/SM-S926B/2026-09-15-nir-persistent-01/RESULTS.md).

**Etapa anterior:** sessões SGPU mantêm contexto/BO_LIST/BOs entre submits. Acumulação
nativa SSBO[16] += 1, sem feedback CPU, passou com outro seed/wrap/controle.
53 submits, incluindo erro de referência intencional; 76 checks host, 170 auditorias.
[Relatório](../../../data/devices/SM-S926B/2026-09-15-session-01/RESULTS.md). Próximo: NIR + sessão persistente.

**Etapa anterior:** `sgpu_pipeline_create_nir` encapsula SPIR-V/NIR/XIR/emissão e libera
NIR temporário. Validado em 43 submits, 76 checks host e 166 auditorias.
Próximo: recursos GPU persistentes entre dispatches.
[Relatório](../../../data/devices/SM-S926B/2026-09-15-nir-constructor-01/RESULTS.md).

**2026-09-15:** integração cliente NIR → pipeline XIR → GPU concluída.
40 submits comparativos com ownership/reuso, fence/readback/guards/wrap/controle;
76 checks host e 162 auditorias. Próximo: construtor SPIR-V/NIR reutilizável.
[Relatório](../../../data/devices/SM-S926B/2026-09-15-pipeline-nir-01/RESULTS.md).

**Atual:** camada XIR normaliza endereços em bytes e separa o contrato de
recurso, sem ampliar NIR.40 submits GPU comparativos,76 host,159 auditorias.
[Técnico](../../../data/devices/SM-S926B/2026-09-14-xir-resource-01/RESULTS.md) ·
[Renomeação e pendências](../../../data/devices/SM-S926B/2026-09-14-quasar-rename-01/RESULTS.md).

**Pipeline:** `sgpu_pipeline_create_xir` agora possui ownership e validação de
recurso no host; falta ligar o cliente NIR a esse objeto e repetir o submit.
[Relatório](../../../data/devices/SM-S926B/2026-09-14-quasar-pipeline-xir-01/RESULTS.md).

Código ativo em `quasar/`; nomes antigos em evidências/builds são históricos.

**Bit17:** recurso256KiB e20000/20004/20008 passaram;40 submits próprios,
76 checks host,155 auditorias. Próximo: predizer3fffc sem ampliar recurso.
[Relatório](../../../data/devices/SM-S926B/2026-09-14-ab-resource256-01/RESULTS.md).

**Último ponto:**1fffc funciona na forma B prevista, sem captura nova;
4 submits e150 auditorias passaram,76 checks host. Bit17 ainda não testado;
exige recurso maior antes de offset20000. NIR fechado.
[Relatório](../../../data/devices/SM-S926B/2026-09-14-ab128-lastword-01/RESULTS.md).

**2026-09-14:** BO128KiB validado isoladamente; B atravessaffff com o mesmo
formato, literal10000, predições10004/10008 passaram.36 submits,76 host,147
auditorias. Largura total desconhecida; NIR/opt-in mantidos.
[Relatório](../../../data/devices/SM-S926B/2026-09-14-ab-resource128-01/RESULTS.md).

**A/B model02:** quantidade relativa à base sustentada por relocação, sem
segunda forma nas fronteiras testadas; largura total desconhecida. Próximo:
validar recurso128KiB antes de testar bit16. NIR fechado e opt-in mantido.
[Relatório](../../../data/devices/SM-S926B/2026-09-12-ab-model-02/RESULTS.md).

**A/B:** regra experimental por offset em bytes validada por predições novas,
sem liberar o NIR. Perfil0..65532 alinhado4, excetoalias64; não é limite da ISA.
[Evidência](../../../data/devices/SM-S926B/2026-09-12-ab-review-01/RESULTS.md).

**Atualização:**1025 preserva a forma1024, mudando literal1000→1004; executado
via NIR. Offsets observados integrados ao lowering, sem aceitar intervalos.
[Retomada](../../../data/devices/SM-S926B/2026-09-12-index1025-review-01/RESULTS.md).

**2026-09-12:** dez passos concluídos;1024 usa forma distinta, não e0501000.
Encoder próprio validado em1023/1024; NIR continua0/1/2. Próximo: capturar1025.
[Evidência](../../../data/devices/SM-S926B/2026-09-12-ten-steps-01/RESULTS.md).

**2026-09-09:** par SSBO63/64 validado em referência e encoder próprio; carry
para bit8 sem mudança de formato observada. Ainda não prova largura total.
[Revisão e resultados](../../../data/devices/SM-S926B/2026-09-09-carry-review-01/RESULTS.md).

**Mais recente, com ADB:** SSBO[2]+1 e índice calculado executados pelo backend
próprio; passes Mesa e push+66 revalidados. 61 checks host,126 auditorias.
Offsets arbitrários ainda não provados.
[Retomada](../../../data/devices/SM-S926B/2026-09-08-index2-gpu-01/RESULTS.md).

**Atualização offline:** passes Mesa folding/algebraic reutilizados;57 checks
host,123 auditorias e seis comparações integrais de programas passaram.
Sem ADB nesta sessão; prova GPU permanece no marco three-steps-03.
[Próxima validação](../../../data/devices/SM-S926B/2026-09-08-upstream-reuse-host-01/RESULTS.md).

**Atualização mais recente:** NIR -> SSBO[1]+1 -> encoder -> CS/fence/readback
comprovado no S926B, com wrap, guards e no-dispatch. Regressões SSBO0 e push
passam;36 checks host e120 auditorias. Índices maiores e [1]+2 ainda rejeitados.
[Retomada dos três passos](../../../data/devices/SM-S926B/2026-09-08-three-steps-03/RESULTS.md).

**Última integração concluída:** NIR distingue PUSH/SSBO0 e seleciona encoder
e convenção corretos. SSBO+1/+2/cópias e regressão push passaram no S926B.
[Retomada](../../../data/devices/SM-S926B/2026-09-08-nir-ssbo-gpu-01/RESULTS.md).

**Encoding SSBO confirmado no backend próprio:** emitter C restrito +1/+2,
input[0] -> output[16], convenção de descriptor isolada, fences/guards/wrap
passaram. Próximo: conectar NIR ao modo SSBO explícito.
[Estado vigente](../../../data/devices/SM-S926B/2026-09-08-ssbo-encoding-01/RESULTS.md).

**Nova referência SSBO:** load +1/+2 e wrap comprovados via Samsung, não pelo
backend próprio. Estado de argumentos difere do modo push; próxima adaptação
está delimitada no [relatório](../../../data/devices/SM-S926B/2026-09-08-ssboread-reference-01/RESULTS.md).

**Retomada mais recente:** cópias locais normalizadas pelo NIR e executadas
no S926B; referência direta equivalente validada antes da GPU.
[Relatório](../../../data/devices/SM-S926B/2026-09-08-nir-copy-gpu-01/RESULTS.md).

**Atualização 2026-09-08: NIR integrado e executado na GPU.** Mesa 24.3.4
spirv_to_nir, dump NIR, lowering restrito e emitter/API existentes passaram
no S926B com +1/+2/+66/+0x12345678, wrap e controles. Legado preservado. Próximo bloqueio:
operações/recursos além do kernel nativo fixo, não CS.
[Retomada NIR](../../../data/devices/SM-S926B/2026-09-08-nir-gpu-01/RESULTS.md).

**Marco vigente: objeto pipeline restrito executado no S926B.** Compila SPIR-V
uma vez, mantém programa próprio e reutiliza-o em dois submits com fence/readback;
binding inválido rejeitado antes da GPU e controle negativo passaram. 88 testes
de evidência passam. Próximo: ownership/reuso de BO de saída entre chamadas.
[Resultados e retomada](../../../data/devices/SM-S926B/2026-09-07-pipeline-01/RESULTS.md).

**Último avanço: literal `0x12345678` capturado e executado em todo o fluxo.**
O compilador Samsung mudou somente o DWORD `+0x10` (`0x42 → 0x12345678`); a
captura, o emissor C, o parser SPIR-V e o template offline passaram no S926B
com fence/readback, wrap e controle sem dispatch. 85 auditorias direcionadas
passam.
[Relatório](../../../data/devices/SM-S926B/2026-09-07-literal12345678-01/RESULTS.md).

**Último avanço: ciclo de recursos/submit extraído para API reutilizável e
confirmado no S926B.** `sgpu_submit_run()` recebe programa/descritor por memória,
cria BO/VA/BO-list/IB/context, submete, espera fence, faz CACHESYNC e retorna
readback/erros brutos. Probe e cliente de chamadas repetidas passaram; quatro
chamadas no mesmo processo fecharam seus fds e duas execuções produziram efeitos
de memória observáveis. VAs relocadas e SPIR-V compacto também passaram.
[Evidências](../../../data/devices/SM-S926B/2026-09-07-submit-api-01/RESULTS.md). O descritor
fornecido pelo chamador também passou com fence/readback; a repetição
instrumentada está em [descriptor-api-02](../../../data/devices/SM-S926B/2026-09-07-descriptor-api-02/RESULTS.md).
Naquele marco, os auditores somavam 77; com o literal novo, a bateria vigente
é de 85 testes, todos passando.

**Último avanço: SPIR-V → frontend/IR → emissor C → GPU confirmado.**
Módulos+1/+66, IDs renumerados, wrap e controle negativo passaram. Dez entradas
incompatíveis/malformadas rejeitadas antes de abrir a GPU. 64 auditorias passaram.
Subconjunto explícito; próximo: API de recursos/submit reutilizável no backend.
[Evidências e reprodução](../../../data/devices/SM-S926B/2026-09-07-spirv-01/RESULTS.md).

## Marco anterior — emissor C

**Último avanço: emissor C integrado executa sem arquivos de captura.**
`src/sgpu_program.c` gera programa/metadata; probe constrói descritor e executa
com fence/readback. +1/+65/+66, wrap e controle negativo passaram. Cinco programas
emitidos no Android conferidos byte a byte; 59 auditorias. Próximo: representação
de shader para alimentar a API, ainda restrita ao kernel conhecido.
[Evidências e reprodução](../../../data/devices/SM-S926B/2026-09-07-emitter-01/RESULTS.md).

## Marco anterior — literal66

**Último avanço: +66 construído localmente e executado com fence/readback.**
Só o literal em+0x10 muda41→42 em relação a+65. Gerador restrito reproduz agora
1/2/64/65/66; 55 auditorias passaram. Próximo bloqueio: literal com vários bytes
(0x12345678), ainda por capturar/validar. Continua dependente do template Samsung.
[Evidências](../../../data/devices/SM-S926B/2026-09-07-add66-01/RESULTS.md).

## Marco anterior — constantes64/65

**Último avanço: fronteira64/65 e construção offline restrita executada na GPU.**
+64 usa 8000C002; +65 usa 8000FF02 seguido de literal41. Ambas passaram com
fence/readback, wrap e controle negativo. Gerador local reproduz1/2/64/65 com
hashes idênticos às capturas; seu arquivo+65 também executou. Ainda depende do
template Samsung. 51 auditorias passaram.
[Resultados e próximo bloqueio](../../../data/devices/SM-S926B/2026-09-07-constants-01/RESULTS.md).

## Marco anterior — add2

**Último avanço: constante +1→+2 isolada em um byte nativo e validada na GPU.**
DWORD +0x0c: 80008102→80008202; restante do programa e IB iguais. Três entradas,
wrap uint32, fence/readback e controle negativo passaram. Próximo: observar uma
constante maior no compilador para delimitar a representação, sem extrapolar ISA.
[Evidências](../../../data/devices/SM-S926B/2026-09-07-add2-01/RESULTS.md).

## Marco anterior — add1

**Último avanço: soma uint32 `value + 1u` confirmada por submit próprio.**
Três entradas, incluindo FFFFFFFF→0, com fence/readback e controle negativo.
Entrada no IB preservada; resultado diferente aparece na memória. Próximo:
comparar captura `+2u` para isolar o campo de constante, sem presumir ISA.
[Evidências](../../../data/devices/SM-S926B/2026-09-07-add1-01/RESULTS.md).

## Marco anterior — índice32

**Último avanço: terceiro índice (32) confirmado com escrita em +0x80.**
Só o byte nativo +0x20 mudou; IB idêntico ao índice16. Dois valores, fence/readback
e controle negativo passaram. Próximo bloqueio: operação aritmética isolada.
[Evidências](../../../data/devices/SM-S926B/2026-09-07-index32-01/RESULTS.md).

## Marco anterior — índice17

**Último avanço: correlação nativa índice 16→17 confirmada por submit próprio.**
Uma única mudança de byte no programa capturado (+0x20: 40→44) deslocou a escrita
de +0x40 para +0x44; IB idêntico, fence/readback em dois valores e controle negativo.
Ainda não é decodificação geral da ISA nem compilador independente.
[Evidências](../../../data/devices/SM-S926B/2026-09-07-index17-01/RESULTS.md).

## Marco anterior — separação de metadata

**Último avanço: bloco +0x140 separado do BO programa; origem zerada.**
Dois valores com fence/readback passaram, assim como o controle sem dispatch.
Isso não prova que o shader consuma a nova cópia. Próximo passo: variante GLSL
de índice 16→17 e comparação do código nativo capturado.
[Evidências](../../../data/devices/SM-S926B/2026-09-07-metadata-01/RESULTS.md).

## Marco anterior — relocação do programa

**Último avanço: programa relocado para `0x100240000` com fence e readback.**
Dois valores passaram e o controle sem dispatch preservou toda a saída.
Instruções intactas; somente um DWORD de metadata e dois campos de IB ajustados.
Próximo bloqueio: separar metadata e determinar seu papel; ainda sem compilador
independente ou RADV funcional.
[Evidências](../../../data/devices/SM-S926B/2026-09-07-program-01/RESULTS.md).

## Marco anterior — relocação de recursos

**Último avanço: saída e descritor relocados; descritor construído pelo probe.**
Seis submits positivos e controle sem dispatch passaram. O snapshot de descritor
Samsung já não é necessário no modo construído. Programa/metadata seguem em VA
fixa; próximo bloqueio é sua separação e relocação.
[Evidências e limites](../../../data/devices/SM-S926B/2026-09-07-relocation-01/RESULTS.md).

## Marco anterior — shader conhecido

**Atualização mais recente: primeiro shader compute executado via submit próprio.**
Quatro testes com fence/readback passaram, usando programa compilado e capturado
do driver Samsung, sem Vulkan/libdrm no processo de submit. Controle sem dispatch:
fence conclui e memória permanece intacta. Ainda não há compilador independente
nem RADV funcional; shader/dados usam VAs fixos da captura.
[Evidências e próximo bloqueio: ABI de recursos/relocação](../../../data/devices/SM-S926B/2026-09-07-shader-01/RESULTS.md).

## Marco anterior da mesma data — command processor

**Marco atual: primeira execução GPU verificável via command processor no SM-S926B.**
BO → VA_MAP → BO_LIST → IB → CS_SUBMIT → WAIT_CS/fence → CPU readback passou
em quatro submits, com três valores de saída e guardas intactas. Não é shader
nem RADV/Vulkan funcional. O primeiro submit falhou com page fault na VA do IB;
adicionar somente EXECUTABLE ao mapeamento do IB resolveu o caso.

[Resultados completos, falha preservada e ponto de retomada](../../../data/devices/SM-S926B/2026-09-07-cs-01/RESULTS.md).
Próximo bloqueio: shader mínimo e estado de dispatch SGPU com origem comprovada.
Probe: `archive/radv-xclipse940/tools/sgpu-cs-probe.c`; build validado: `build-cs-20260907-02`.

## Snapshot histórico preservado — 2026-09-06

The table and paragraphs below are the 2026-09-06 snapshot. They intentionally
retain the then-current “CS pending” wording; the 2026-09-07 reports above are
the authoritative update.

O trabalho avançou para **memória/VM, importação e sincronização por CPU validadas
no SM-S926B via ADB**, sem root e com SELinux Enforcing. Ainda não há prova de
submissão ou execução de shader pela GPU por estes probes.

[Resultados e logs da execução no aparelho](../../../data/devices/SM-S926B/2026-09-06-bringup/RESULTS.md).
O contrato para continuar no estágio CS está em
[CS_BRINGUP.md](../module/CS_BRINGUP.md).

O achado principal é um defeito verificável no `test_standalone` fornecido: passa
tipo `1` a `amdgpu_bo_import`, enquanto a biblioteca fornecida exige `2` para
DMA-BUF e retorna `-1` para `1` antes de PRIME. O antigo diagnóstico de heap
incompatível não pode ser inferido desse erro. O substituto é
`archive/radv-xclipse940/build-android/sgpu-import-probe`, com fonte disponível.

| Área | Evidência e estado atual |
| --- | --- |
| Identidade | IDs Vulkan/DRM separados; ID Vulkan corrigido para `0x02600200` conforme JSON |
| Memória nativa | Novo probe passou GEM_CREATE, CPU, VA_MAP/UNMAP e CLOSE; 10/10 repetições |
| Importação | PRIME e libdrm passaram em system/system-uncached; 4 KiB e 64 KiB via libdrm; 10/10 repetições |
| VA de BO importado | Map/unmap passou nos dois heaps |
| Contexto e sync_file | Criação/liberação, CPU signal/wait, export/import e timeout após reset passaram |
| Build | NDK r27/API 34/AArch64; manifest de hashes e análise estática |
| Testes host | Código C de perfil/VA executado no PC; auditoria estática do binário antigo |
| CS, fence e compute GPU | Ainda não implementados nos novos probes nem demonstrados por eles |
| Integração RADV/Eden/WSI | Pendente; os binários empacotados não comprovam execução independente |

Próximo marco: CS mínimo e fence GPU, seguidos de shader com readback GPU.
Syncobj sinalizado por CPU não comprova conclusão de trabalho GPU. O aparelho
conectado é SM-S926B; as capturas antigas SM-S721B permanecem separadas. O hash
da libdrm do SM-S926B corresponde exatamente ao binário auditado.

- [Achados, hashes e endereços ELF](../module/LOCAL_FINDINGS.md)
- [Build, testes e comandos para o aparelho](../../../quasar/BUILDING.md)
- [Validação local: 13 testes, build e limites](../module/VALIDATION-2026-09-06.md)

Os documentos antigos permanecem como histórico. Em particular, dizer que toda
VA/VM está sem evidência contradiz `probe_SM-S721B.txt`; dizer que o port está
completo contradiz a ausência de execução demonstrada e de integração fonte validada.
