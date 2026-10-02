# Cuphead0022 FAIL; captura GPU diag6 validada (2026-10-02)

SM-S926B / Xclipse940 / Android16, sem root, uid shell, Mesa26.3.0-devel,
base `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`. Usuário pediu parar o hang
primeiro. **Não há fix do Cuphead confirmado nesta rodada. Produção0001–0022.**

## Falha real e por que mudar a captura

Cuphead0022 PID14243, driver confirmado por maps/hash; GFX fence presa
18:15:03.183, acquireFence.184, DEVICE_LOST18:15:05.242, GTO214→215/GPF0.
Usuário relata travamento mais rápido; header→loss73,995s não mede gameplay.
~2,49GB/93BOs populated após perda, VmSwap de RAM410804KiB: não prova OOM/GPU swap.
Logs capturados antes de encerrar, sem probes concorrentes.
[Captura escopada0022](../2026-10-02-vertex-prolog-11/capture0022/device-summary.json).
0022 corrige prolog/GPL nativo, mas **não resolveu o hang do Cuphead**.

Recorder de sync/memória sozinho não conserva bytes do IB/shaders executados.
Reutilizamos o trace/report existente do RADV, que identifica o ponto escrito
pela GPU e salva o command stream e estado de pipeline. Sem transplantar
encodings do920/530, sem elevar guard, sem mudar configs/cache do jogo.

## diag6-hang — diferença de comportamento explícita

0001–0022 + recorderdiag3 + observerdiag5 + addonGPUreport.
Default liga HANG/NO_UMR quando QUASAR_DIAG está habilitado: **wait-idle por submit,
breadcrumbs GPU e abort no hang detectado**. Isto serializa, pode reduzir FPS
ou mascarar corrida; não é fix nem comparação de desempenho idêntica à produção.
Desligar QUASAR_DIAG_GPU_TRACE só nos controles assíncronos, não no teste sugerido.
Nenhuma política WAIT_AVAILABLE/UF0, timeout maior ou capability diferente.

Controle QUASAR_DIAG_SNAPSHOT_CS=1 força snapshot **após sucesso**, rotulado
gpu_hang=0, sem abort/perder device. Default0 no pacote/jogo. Interpretação dos
descriptors no relatório usa desc_gfx_level; só diagnóstico, sem alterar encoding.

## Controles no S926B — PASS, sem jogo aberto

- Logger on/off: quatro threads, errno preservado, off silencioso; file403 eventos,
  stderr/logcat últimos384 idênticos, rate limit16. **CPU only**, faults sintéticos.
- Snapshot positivo após primeiro submit GPL: Trace ID5, mainIB com breadcrumbs,
  prolog/epilog, shaders VS/FS, dois SPIR-V válidos, NIR/programaACO, registradores
  e address binding report. Depois continua com readbacks corretos/exit0.
- Synthetic fault depois de dois CS: ring inclui vs.prolog.bind e FORENSIC;
  readbacks1/512 draws continuam PASS; não é GPU hang real.
- Vertex: static/GPL/dynamic × dois alinhamentos válidos, 1/512 draws,
  wrong=0/guard_violations=0, logger e autoGPUtrace ativos.
- Dependência finita: trace automático **explicitamente desligado apenas aqui**,
  dispatchcompute~791ms, GFX esperando semaphore pendente; STALL_CTX/resetflags0,
  wait=busy e dependência identificados, depois compute/GFX concluem, wrong=0.
  Isto valida o classificador sem causar timeout do kernel.
- Regressão com autoGPUtrace ativo: triangle3/3, opaque/nativeDMA PASS,
  AHB14/14, quatro rounds/256MiB, wrong=0/guardas=0;
  **220/220** readbacks byte-identical0019, nenhum faltante/diferente/extra.
- GTO215/GPF0 estáveis em todos os sete controles, counters before/after iguais.
  ABI/P6/14casos robust anteriores **não rerodados**, TF conhecido FAIL não repetido.
- Replay22+3/112 PASS, build/link NDK29/API34 PASS. **39 testes host PASS** e
  shell syntax verificados separadamente; verificador usa fixtures, não GPU.

[Verificação nativa](verified.json), [logger](logger-verified.json),
[logs dos controles](raw/controls/), [vertex](raw/vertex/),
[regressão](raw/regression/), [hashes220](readback-manifest.json), [replay](replay.json).
Binários de frame integrais permanecem no output ignorado.

## Limitações honestas

LLVM indisponível: DISASM é fallback print_program do ACO, não machine disassembly.
UMR desabilitado/rootless: nenhum wave/PC real. dmesg negado. BO ranges não
ativados (allbos altera residency), mas address bindings/recorder disponíveis.
Relatório positivo de um submit concluído valida gravação/parse/retorno, **não
execução do ramo de hang real** nem identificação do trabalho do Cuphead.
Dependência externa presa pode impedir execução do IB; analisar proveniência
das fences junto com trace ID/pipeline. Registradores globais não atribuem culpa.

Source audit do XFB: gfx_levelGFX10_3 seleciona fallback legacy para shader com
streamout, enquanto ISAACO é GFX11. É um limite estrutural a investigar, não
causa do Cuphead demonstrada: extensão habilitada não prova uso. Não repetimos
o probe conhecido por causar TDR nem desligamos extensão globalmente às cegas.

Primeiro ensaio de regressão diag5 parou por fstri.vert.spv ausente, sem timeout;
foi excluído, staging corrigido e rerodado em diretório novo. Primeiro snapshot
diag6 precedeu a correção de interpretação de descriptors; só o snapshot FINAL
em raw/controls/snapshot valida o SO entregue. Logger build inicial falhou com
-lpthread (Android usa libc), corrigido sem mudar fonte; build final PASS.

## Gameplay posterior — progresso real no diag6, não fix isolado

Usuário selecionou o ZIP e confirmou: passou do ponto de hang no Cuphead,
depois GTA SA rodou no Ludashi; iniciou GTA SA no GameNative. Nenhum probe GPU
rodou junto dos jogos. O contador global permaneceu GTO215/GPF0.

| Caso | Captura | Progresso observado | Estado honesto |
| --- | --- | --- | --- |
| Cuphead/Ludashi, PID27736 | 162 STAT_SYS,161,210s entre STATs | GFX done38761, compute1203; sem FAULT/STALL | TESTED; usuário passou do ponto de hang, sem fix de produção provado |
| GTA SA/Ludashi, PID31249 | recorder84 STAT_SYS,83,129s | ctx3/GFX done11737; sem FAULT/STALL | TESTED; usuário relata rodando bem |
| GTA SA/GameNative, PID4438 | 219 STAT_SYS,220,400s | ctx2/GFX done28401, compute818; sem FAULT/STALL | TESTED; usuário relata sem artefato e concluiu a rodada |

[Resumos escopados](gameplay/). Estas durações são **janelas de STAT**, não
tempo de gameplay, sessão completa, FPS ou prova de estabilidade prolongada.
Cuphead confirmado por maps/hash; GTA/Ludashi via READY/ENV de driver/GPU_TRACE
e recorder; GameNative via READY/GPU_TRACE/logcat. **run-as GameNative negado:
pacote não debuggable**, portanto maps/hash do SO e recorder privado não obtidos
nessa sessão. Logs completos/ENV permanecem ignorados. Recorder Cuphead deixou
de estar disponível após a troca de lançamento; logcat previamente salvo conserva
os STATs da janela. Não inventar observação até o instante final desse jogo.
Ludashi usa Proton11/DXVK2.3.x; GameNative Proton10/DXVK2.7.1-gplasync.
Não tratar launchers diferentes como A/B de uma variável. Usuário respondeu:
**corrupção presente no Ludashi, não vista no GameNative** (GTA desta sessão).
Cuphead/GameNative não foi testado nesta rodada. FPS não informado/medido.
Não é validação de pixels/readbacks dos jogos.

Diferenças verificadas: Ludashi RESOURCE_TYPE=auto/BCN_CACHE=1 versus
GameNative opaque/0; ambos mostram Wrapper e BCn=3/presentmailbox. Proton/DXVK
também diferem. [Comparação sanitizada](gameplay/launcher-comparison.json).
Não culpar só o Wrapper (presente nos dois), nem afirmar bug apenas de configuração:
o stock passava com as configurações do Ludashi pelo relato anterior.
Próximo visual A/B: mesmo diag6/game/container Ludashi, mudar **só**
WRAPPER_RESOURCE_TYPE=opaque; se não bastar, restaurar e testar **só** BCN_CACHE=0.
Nenhuma dessas configurações foi alterada automaticamente.

Audit do HANG: além de wait-idle1s por submit, o RADV limita max_cs_submission
a1, evitando chaining **entre command buffers**, e segura trace_mtx entre queues.
Também insere WRITE_DATA/NOP de trace/pipeline e retém shader info. Chaining
interno de IBs ao crescer um command buffer não é eliminado por batch1.
Logo, não atribuir o sucesso somente a uma espera ou chamar corrida provada.
Separar esses efeitos em controle nativo/real antes de promover um workaround.
Não houve aumento de timeout, remoção do guard ou mudança de capabilities.

Preparado [diag7-split](../../../../quasar/radv-integration/mesa-26.3-devel/submit-batching-20261002/README.md):
22 + recorderdiag3 + observerdiag5 + somente batch1 no pci73a0.
Replay22+3/112 PASS; produção antes/depois22/104 PASS. Não foi compilado nem
executado na GPU; **HOST REPLAY ONLY / GPU/GAME NOT TESTED**, sem ZIP enviado.
Não liga HANG/idle/mutex/trace, não substitui o diag6 que o usuário testou.
SINGLE_CS=0/1 permite controle no mesmo binário após compilar/validar múltiplos CBs
e waits/signals. [Replay](split-only-replay.json). Uma espera CPU global não deve
virar fix de produção sem tratar submissões que aguardam sinais futuros do host.

Novo summarizer de progresso por PID tem6 testes host PASS: dedup/privacidade,
counter+1/fault não viram sucesso, banner desconhecido não vira diagnóstico.
Status sem falha na captura nunca produz stability_pass/hang_fix_proven=1.

## Entrega e próximo passo necessário

ZIP **AMD_RADV_Quasar_v0.2.2_diag6.zip**, IDQuasar-v0.2.2-diag6:
4.410.279B, SHA256 `9580880cb0e33b6742490b7f34de3e271945f9997163bc464d46aed07f585d3b`.
SO18.302.192B, SHA256 `fb1fabdd34cb8a96327e9490db294e0ecf414d2c1d7549e08003766f75bdd2e3`,
BuildID438bcfc5739652434f73088df603f22bbdab50ca. Só meta.json/SO na raiz.
Enviado para `/sdcard/Download/AMD_RADV_Quasar_v0.2.2_diag6.zip`, hash remoto igual.
[Manifesto](artifact-manifest.json). Driver selecionado pelo usuário; configs não alteradas por nós.

O usuário já selecionou/testou diag6 nos jogos descritos e concluiu a rodada.
Nenhuma variável nova obrigatória; não usar SNAPSHOT_CS no jogo.
Em novos testes, capturar logcat/recorder antes de trocar launcher ou jogo,
pois o launcher pode limpar usr/tmp; radv_dumps pelo run-as onde permitido.
**Cuphead/GTA diag6 TESTED**, progresso descrito acima; hang report real NOT TESTED.
Não chamar corrigido: necessário distinguir timing/concorrência/batch de instrução/recurso.
A correção de produção será baseada no trabalho capturado e exige contraprova.

Fonte/build externos devolvidos à produção22; [replay](production-restored-replay.json),
[rebuild byte-identical ao0022 original](production-restored-binary.json).
Archive thin gerado com objeto de logger preservado no output antes de reconstruir;
nenhum dado do usuário apagado. Junction mantém Quasar/ChatGPT-quasar alinhados.
Fechamento solicitado na main: código, documentação e evidências sanitizadas;
logs/ENV privados e builds fora do Git. Todas as mudanças anteriores preservadas.
Verificação de fechamento: **45 testes host focados PASS**,11 runners shell e4
scripts PowerShell com syntax PASS; controles nativos salvos revalidados,220/220.
Não rerodamos GPU junto dos jogos nem afirmamos suite histórica completa PASS.
[Verificação de fechamento](closure-verification.json), [saída host](host-tests.log).
