# Quasar — BOs persistentes e acumulação escalar na GPU

## Resultado

Confirmado no S926B: um único contexto, BO_LIST e quatro BOs permanecem vivos
durante três submits, com seqnos 1/2/3. O teardown acontece somente no close.
Um novo experimento opt-in executa SSBO[16] += 1 duas vezes; o terceiro submit
omite dispatch e preserva o resultado. A CPU semeia o BO uma vez e não escreve
no output entre submits. O segundo shader consome o resultado do primeiro.

53 submits nesta etapa: 12 de persistência, 40 de regressão NIR/legacy e 1 teste
com referência propositalmente errada. Nos 52 casos normais: 38 efeitos de uma
palavra e 14 controles sem mudança; todos com fence, CS/WAIT raw=0 errno=0,
readback/guards corretos. O caso de referência errada completa na GPU, escreve
6, recebe expectativa 7 e retorna -EIO; a evidência dessa falha foi preservada.
76/76 checks host e 170/170 auditorias passaram. Nenhuma captura nova necessária.

## Etapas isoladas

1. Separar lifetime dos recursos: open/step/close, usando o programa push+1 já
   comprovado. A primeira saída é realimentada como push pela CPU, apenas no IB.
   Esse baseline comprova persistência, mas usa feedback CPU explicitamente.
2. Depois do baseline, alterar somente o DWORD de load do shader SSBO:
   offset 0x1c, e0500000 → e0500040. É a predição da forma A para byte offset 64,
   onde também fica o store fixo output[16]. O cliente compara os programas
   completos e exige exatamente essa única diferença. IB/descriptor inalterados.
3. Confirmar acumulação in-place, outro seed, wrap e controles; verificar
   regressão do wrapper one-shot e rejeição de sessão após erro de verificação.

## Código/API

- sgpu_submit_session_open faz alloc/map/upload/seed/BO_LIST uma vez, copiando
  os dados necessários. Programa/descriptor CPU do chamador são emprestados
  apenas durante open. FILE de log precisa continuar vivo até close.
- sgpu_submit_session_step recompõe o IB, faz caches/CS/WAIT/readback e estados,
  mantendo fd/VM/contexto/BOs/list. Não reinicializa output. Baseline de guards
  é o conteúdo anterior completo; controle exige preservá-lo, e não sentinel.
  Exige efeito de uma palavra nos passos com dispatch, pois continua sendo API
  diagnóstica com resultado esperado. Steps são bloqueantes e single-threaded.
- sgpu_submit_session_close faz o teardown uma vez. Recebe o último result e
  preserva seu status (ou result inicializado a zero se não houve step).
  Consome a sessão; IDs deixam de ser válidos depois de close.
- sgpu_submit_run virou wrapper open → um step → close e mantém o contrato
  externo one-shot. Os cinco pares NIR/legacy foram recompilados e reexecutados.
- Falha após iniciar um step invalida a sessão para novas submissões. Argumento
  inválido antes de começar retorna -EINVAL sem invalidar recursos. Se completion
  estiver desconhecida, close mantém o tratamento anterior: evita VA/GEM teardown
  explícito e deixa retirement para o release do fd.
- sgpu_program_emit_ssbo_inplace_add1 gera o candidato restrito ao byte 64/+1;
  sgpu_submit_request.ssbo_inplace exige SSBO, input_index=16, output[16], BO64KiB,
  sem ssbo_rule/split_metadata/descriptor externo. Validação compara os 65536 bytes
  com esse emissor. APIs genéricas de offset continuam rejeitando alias em 64.
- tools/sgpu-session-client.c, tools/sgpu-session-failure-client.c;
  scripts/test-session-device.ps1; opções -Session/-SessionFailure no build.

O bloco de programa copiado para o BO sobrevive à sobrescrita do buffer CPU do
cliente. IB volta para CPU antes de ser reescrito entre steps; output passa por
cache GPU antes do submit e cache CPU depois do fence. Readback entre os steps
observa os resultados; não os realimenta no caso SSBO in-place.

## Resultados por série

Pastas em data/devices/SM-S926B, prefixo 2026-09-15-session-, sufixo -01:

| Série | Seed | Step 0 | Step 1 | Controle | CPU feedback |
| --- | --- | --- | --- | --- | --- |
| push | 13579bdf | 13579be0 | 13579be1 | 13579be1 | sim, via push |
| inplace | 13579bdf | 13579be0 | 13579be1 | 13579be1 | não |
| inplace-different | 2468ace0 | 2468ace1 | 2468ace2 | 2468ace2 | não |
| inplace-wrap | ffffffff | 00000000 | 00000001 | 00000001 | não |

Em cada sessão: CTX_ALLOC=1, GEM_CREATE=4, VA_MAP=4, BO_LIST_CREATE=1,
uploads=1, CS=3, WAIT=3 e um único teardown depois do terceiro readback.
Context/list=1; handles IB/output/program/descriptor=1/2/3/4; seqno=1,2,3.
Guard scan de 65536 bytes, changed_words=1/1/0, bad_guards=0.

Regressões reg-ssbo0/1023/1024/1025/push66: 8 submits cada, mesmos resultados
da etapa NIR constructor (inclusive wrap/control). Uma sessão por caso.
Host: 12 programas exportados byte a byte iguais aos da etapa anterior.

failure: argumento inválido retorna -22 sem CS; step válido escreve 6 enquanto
a referência intencional exige 7, retornando -5 com fence completa e guards
intactos. Step seguinte é recusado com -5 antes de CS; close preserva -5 e fecha
fd normalmente (retirement_deferred=0). PASS do teste significa política de erro
correta; o submit com referência errada continua registrado como result=FAIL.
Não houve injeção de timeout/hang/reset. O ramo de retirement pendente foi
preservado e inspecionado, mas não exercitado por falha real nesta sessão.

## Diagnósticos/ABI

S926B / RQCWC05E23D / firmware registrado nos identity.log. Todos os estados
acessíveis antes/depois: hangs/reset/flags/state2_flags/fault_count=0. Logcats
coletados antes/depois sem matches do filtro de faults/hangs/resets/timeouts GPU.
Dmesg negado/exit1, preservado: não há alegação sobre logs kernel inacessíveis.

BOs65536, alinhamento4096; VA IB08000000, output300080000, program100240000,
descriptor100050000. IB1024, start/size alignment32. IP1/instance0/ring1,
chunkID1/length_dw8/flags0; BO_LIST de quatro entradas. Fence via CS seqno/WAIT_CS,
sem syncobj. Deadline WAIT2s; timeout externo40s. Run.log registra IB completo,
chunk pointers, handles, caches, VAs, deadlines, ioctl raw/errno, contexto e close.

Não surgiram novos valores de ABI kernel. A observação nova de encoding é a
predição e0500040 no load scalar para byte64, compondo com o store já conhecido
nesse mesmo endereço. Isso confirma somente o perfil observado de alias/+1.
Não demonstra comportamento de alias genérico, vetores, outros opcodes ou threads.

## Proveniência e limites

Comportamento observado: recursos mantidos vivos e acumulação 32-bit in-place,
com wrap e controle. Inferência confirmada nos casos: regra A do byte offset
também funciona com load/store alias nesse escalar. Sem nova decodificação geral
da ISA. Programme/descriptor/IB continuam baseados nas formas evidenciadas antes;
programa foi gerado pelo emissor, sem carregar arquivos nativos Samsung.

NIR não foi ampliado: índice16 de entrada continua rejeitado no construtor NIR.
O novo perfil é um experimento nativo opt-in. Não é um allocator/binding API
genérico: programa e conjunto de recursos ficam fixos por sessão e os BOs ainda
são criados internamente. Não há concorrência nem submissions assíncronas.

## Artefatos e reprodução

- build-session-push-20260915-01: primeira compilação, não executada; análise
  estática encontrou dead store de rc no wrapper. Corrigido antes do hardware.
- quasar/build-session-push-20260915-02: baseline executado;
  SHA256 B6DF0428A3E42CA555C29E1ABAFFEC51A23328A4FB5D85C3334744EADAAAC648.
- quasar/build-session-inplace-20260915-01: três seeds in-place;
  SHA256 A7702C9E2A3A98BDA7F065733F68BA652277CD0BDFC1B6307D1385EE1FB1CC0F.
- quasar/build-session-failure-20260915-01: erro de referência intencional;
  SHA256 3D89534D6DBFB352F65A3E9DCC270A45B6E3308DC441FBA9E70B2473606E8C81.
- quasar/build-session-nir-android-20260915-01: regressão40;
  SHA256 E2BB82E01B10673CED18BACD6727DE4D0F1380A3E262173F27A5946E3B339C10.
- quasar/build-session-nir-host-20260915-01; checks em
  data/devices/SM-S926B/2026-09-15-session-host-01. Manifests/snapshots nos builds.
- test_session_evidence.py acrescenta 4 auditorias. O primeiro filtro do teste
  confundiu va_flags/cache flags com flags de fault; foi corrigido para conferir
  somente as linhas de estado. As 170 auditorias finais passaram.

Da raiz C:/Users/alvaro/Documents/radv, sempre escolhendo saídas novas:

```powershell
./quasar/scripts/build-submit-client.ps1 -Session -OutputDirectory quasar/build-session-repro-01
./quasar/scripts/test-session-device.ps1 -Binary quasar/build-session-repro-01/sgpu-session-client -ReportDirectory data/devices/SM-S926B/session-repro-push-01 -RemoteDirectory /data/local/tmp/quasar_session_repro_push_01
./quasar/scripts/test-session-device.ps1 -Inplace -Seed 0xffffffff -Binary quasar/build-session-repro-01/sgpu-session-client -ReportDirectory data/devices/SM-S926B/session-repro-wrap-01 -RemoteDirectory /data/local/tmp/quasar_session_repro_wrap_01
./quasar/scripts/build-submit-client.ps1 -SessionFailure -OutputDirectory quasar/build-session-failure-repro-01
./quasar/scripts/test-session-device.ps1 -Binary quasar/build-session-failure-repro-01/sgpu-session-client -ReportDirectory data/devices/SM-S926B/session-repro-failure-01 -RemoteDirectory /data/local/tmp/quasar_session_repro_failure_01
./quasar/scripts/build-nir-client.ps1 -HostOnly -OutputDirectory quasar/build-session-host-repro-01
$python='C:/Users/alvaro/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
& $python quasar/tests/run_nir_host.py --client quasar/build-session-host-repro-01/sgpu-nir-client.exe --shader-tools C:/Users/alvaro/AppData/Local/Android/Sdk/ndk/27.0.12077973/shader-tools/windows-x86_64 --output data/devices/SM-S926B/session-host-repro-01 --ssbo --ssbo-index1 --ssbo-index2 --folding --algebraic --export-programs --wide-offsets
& $python -m unittest discover -s quasar/tests -p '*evidence.py'
git diff --check
```

Outros seeds: 0x13579bdf e 0x2468ace0 com -Inplace e diretórios novos. Para
regressão Android, build-nir-client com -MesaBuild archive/radv-xclipse940/
deps-nir-20260907/build-android-repro e test-nir-device; comandos exatos nos
inputs/run.json de reg-*. Falhas e resultados anteriores não foram sobrescritos.

## Onde parou / próximo bloqueio

Persistência SGPU e acumulação in-place nativa comprovadas. Próximo: conectar
uma sessão persistente ao pipeline NIR, habilitando explicitamente o perfil
input[16]/output[16]/+1 agora observado. Hoje o pipeline chama o wrapper one-shot
e o lowering NIR ainda recusa input_index16. Esse é o próximo ponto de integração;
não exige inferir novos encodings para repetir o experimento via SPIR-V.
