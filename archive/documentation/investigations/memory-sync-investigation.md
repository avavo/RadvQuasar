# Investigação de memória, VA, lifetime e sync — Xclipse 940 (2026-10-02)

> Histórico arquivado em 2026-10-03; [estado vigente](../../../docs/current-status.md).

**Vigente: diag6-hang validado para captura, Cuphead0022 FAIL e causa OPEN.**
Fences GFX/DEVICE_LOST/GTO+1 reais; snapshot de BOs populated não prova OOM.
Nova instrumentação reutiliza trace/report RADV para conservar mainIB,
breadcrumbs GPU, SPIR-V/NIR/programaACO/prolog/descriptors/registradores.
Default wait-idle/abort muda timing: pode mascarar concorrência, nunca chamar fix.
Logger/native snapshot/dependência finita/220readbacks/AHB/memória PASS, GTO215
estável. **Diag6 game TESTED**: Cuphead passou do ponto que travava e GTA SA
rodou no Ludashi pelo relato; STAT161,210s/83,129s sem FAULT/STALL/GTO novo.
GTA GameNative STAT220,400s de progresso/GTO215/GPF0. Usuário: visual só no Ludashi,
GTA GameNative sem artefato. RESOURCE_TYPE auto/cache1 versus opaque/0; também
Proton/DXVK diferentes, não A/B causal. FPS não medido. Diag7-split preparado,
host replay PASS; compile/GPU/game NOT TESTED, não enviado.
HANG report real NOT TESTED. HANG também usa batch1/mutex, evita chaining entre
command buffers e mantém shader info; nenhum efeito foi isolado ainda.
Wave/PC/UMR/dmesg indisponíveis rootless,
machine disassembly ausente sem LLVM. Produção22 restaurada, SO idêntico;
ZIPdiag6 entregue separadamente, sem config/cache edits ou timeout maior.
[Evidência atual](../../../data/devices/SM-S926B/2026-10-02-gpu-report-12/RESULTS.md).
Os parágrafos seguintes são snapshots anteriores à validação diag6.

**Vigente: prioridade é parar o hang; causa física continua OPEN.**
0022 corrige tabelas de formato de vertex prolog/GPL, reproduzidas nativamente
como frame preto em0021 e PASS após dois fixes. Nenhum controle novo causou TDR,
GTO214/GPF0 nos controles. **Cuphead0022 TESTED / FAIL** no teste posterior:
maps/hash do SO corretos, fence GFX18:15:03.183 e acquireFence.184 presas,
DEVICE_LOST18:15:05.242, GTO214→215/GPF0. ~2,49GB/93BOs populated após loss;
RAM VmSwap410804KiB não é GPU swap nem prova OOM. Não atribui job culpado.
Header→loss73,995s; relato de travar mais rápido, gameplay sem timestamp controlado.
GTA0022 NOT TESTED. 220/220 preservados nativamente; hang do Cuphead não resolvido.
Diag5-prolog separado corrige o clock antes do lock, observa reset durante STALL
e grava binds de prolog no ring. Não inclui avail/UF0 nem altera timeout.
Build/replay22+2/112 PASS; controles no device/GPU/game NOT TESTED porque ADB
desconectou antes do envio. Fonte/build externos de volta à produção22.
[Evidência e limites](../../../data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md).
As atualizações seguintes são snapshots anteriores à rodada0022.

**Atualização vigente: Cuphead 0020 e 0021 TESTED / FAIL.**
0021 PID16215/SO hash correto: fences GFX sem sinal às 17:14:28.469/487,
acquireFence também; DEVICE_LOST17:14:30.717, GTO213→214, GPF0. Header→loss
67,902 s contra108,859 s no 0020, sem igualar instante de gameplay. ~2,49 GB,
87 BOs todos populated após perda, processo vivo/sleeping; não prova OOM.
Nenhum probe concorrente. Corrupção não resolvida pelo relato do usuário.
[Logs0021](../../../data/devices/SM-S926B/2026-10-02-visual-delay-10/capture0021/launch-summary.json).
Último hang capturado: fence GFX do launcher sem sinal em 3 s às 16:36:42.145,
DEVICE_LOST às 16:36:44.354; GTO 212→213, GPF=0. Outra fence GFX também
ficou presa; isso não identifica outro processo como culpado. ~2,60 GB GPU,
94 BOs todos populated no snapshot posterior; VmSwap é RAM do processo,
não prova de GPU swap/leak/OOM. Corrupção já presente antes da perda do device.
0020 sem recorder: não reconstruir CS/import/lifetime inexistentes no log.

0021 honra `no_delay_alu` no ACO (SOURCE), remove emissão no dump (MEASURED),
preserva regressões. Novo probe de layout/stride: 534 readbacks entre Samsung,
0020 e 0021, direto e Wrapper/BCn, mais 120 checks AHB; sem erros/TDR novos.
Não cobre shaders reais, todos os formatos/mips nem lifetime do jogo.
ENV tem `WRAPPER_USE_BCN_CACHE=1`; binário contém cache em decompressor CPU,
mas uso no caminho compute/texture ruim **NOT PROVEN**. Nenhum cache apagado.
Sem prova para desabilitar DCC/tiling/globalmente ou culpar memória.
0021 Cuphead gameplay/visual **TESTED / FAIL**, GTA0021 NOT TESTED;
sem addons avail/UF0, guard antigo mantido.
Recuperação diferente de diag3/4 é comparação confundida, não regressão VOPD provada.
[Evidência e limites](../../../data/devices/SM-S926B/2026-10-02-visual-delay-10/RESULTS.md).

O parágrafo seguinte é o snapshot anterior ao teste do Cuphead 0020.

**Atualização posterior às capturas abaixo:** 0020 corrige um defeito real de
codegen ACO: scheduler VOPD ignorava a capacidade desligada pelo RADV.
`robust_texel` padrão falhou com VOPD (32 sentinels, timeout observado);
mesmo 0019 com só `nosched-vopd` passa, assim como 0020 sem variável.
Sete casos compute em padrão e wave64, incluindo image-store readback, passam
sem incremento de GTO. Isso dá um candidato concreto para os jogos, **não prova
que os TDRs/corrupção do Cuphead são causados por ele**. Gameplay 0020 NOT TESTED.
Memória/leak/sync continuam com os limites descritos nesta investigação.
[Evidência 0020](../../../data/devices/SM-S926B/2026-10-02-vopd-fix-09/RESULTS.md).

Também confirmado por fonte: `diag_ring_lines` e `diag_forensic` capturam `now`
antes do lock; submit posterior pode causar underflow unsigned. O STALL do
PID11024 às 10:34:01 com `age_ms=18446744073709` é inválido para inferir duração.
GTO ficou em 43 nessa janela; não eliminar o TDR real dessa sessão às 10:44:20.
Correção do logger **PENDENTE**, não parte do 0020. Stalls UF0 de 2–5 s com
progressão e GTO permanecem evidência real.

Escopo: por que Cuphead (DX11/x64) e GTA SA (DX9/x86) perdem o device com o Quasar no
SM-S926B, sem aplicar fix especulativo. Base: Mesa `26.3.0-devel` `e1f3f372` + série
**0001–0019**; addons **diag3/diag4** fora da série. Controles iniciais:
[`diag3-07`](../../../data/devices/SM-S926B/2026-10-02-memsync-diag3-07/RESULTS.md).
Capturas de Cuphead e A/B vigente:
[`cuphead-memsync-08`](../../../data/devices/SM-S926B/2026-10-02-cuphead-memsync-08/RESULTS.md).

Rótulos: **MEASURED** (medido no aparelho nesta rodada), **CAPTURED** (capturado de execução
anterior ou de binário), **SOURCE** (lido em código-fonte), **INFERRED**, **UNKNOWN**.
Hipóteses: **PROVEN / SUPPORTED / OPEN / REJECTED**, como definido no pedido.

## 1. Resumo

1. **PROVEN (MEASURED, controle A/B):** o caminho de present do Quasar bloqueia a thread que
   submete até a GPU terminar o trabalho anterior. Um `vkQueueSubmit` sem command buffers que
   espera um semáforo de um dispatch de ~800 ms leva **795–799 ms** no Quasar (6/6), contra
   **0,02–0,05 ms** no driver Samsung (6/6). Contador interno: espera de materialização de
   794 521 µs. Com a variante `diag3-avail` (guard do JimVulkan `56c6729`, ver §4) a chamada
   leva **0,09–0,20 ms** (6/6) e a espera interna cai para 9 µs.
2. **SUPPORTED:** essa espera é o mesmo ponto que gerou a primeira falha do Cuphead (diag1):
   `sync.materialize` em `ac_drm_syncobj_wait_materialized`, `ETIME` após 5,08 s, e daí
   `VK_ERROR_DEVICE_LOST` (CAPTURED, 2026-10-01). O guard transforma "o último CS da fila não
   terminou em 5 s" em perda do device. **Por que o CS não terminou continua OPEN.**
3. **REJECTED (SOURCE):** reutilização de BO de IB antes do fence por cache do winsys. Os dois
   caches de IB herdados (`radv_xclipse_ibcache_*` e `ws->ib_cache`) são código morto no Quasar:
   a flag `RADEON_FLAG_XCLIPSE_CACHEABLE` nunca é atribuída e `radv_xclipse_ib_cache_get/put`
   não têm chamadores.
4. **TESTED / FAIL (MEASURED):** Cuphead com **diag3-avail** continua tendo stalls/timeouts de
   GPU, sem marcador FAULT/device loss do guard. Três sessões: +43 / +1 / +64 no contador
   global GTO, total 108. A sessão aparentemente estável não era controle de gameplay;
   o usuário avançou do menu ao ponto de travamento. GTA diag3 e Samsung equivalente nesta
   rodada continuam **NOT TESTED**.
5. **Pressão de memória não é leak:** há picos temporários de 6,15/6,22 GB no kernel, depois
   queda para ~2,60 GB. Muitas janelas de timeout têm BO create/destroy constantes e bytes
   todos populated. Isso enfraquece churn contínuo/leak monotônico, não exclui eventos
   anteriores de reclaim ou um recurso específico incorreto.
6. **Próximo A/B entregue:** `diag4-uf1/uf0` têm a mesma base avail + consultas de reset durante
   STALL; só UF0 omite o chunk user fence no GFX do 940. Ambos nativamente 220/220 = 0019,
   AHB 14/14, image-memory PASS, GTO 108→108 nos controles nativos. Depois, **Cuphead UF0
   TESTED / FAIL**: GTO +25, STALL_CTX flags=RESET sem GUILTY. Retirar user fence não é fix
   suficiente. UF1 equivalente/GTA diag4 NOT TESTED, causa física **OPEN**.

## 2. O que o ring do diag1 já mostra (CAPTURED, reanálise)

Ring de 256 eventos do Cuphead, PID 491, últimos ~22 ms antes da falha. O ciclo por frame é:

```text
CS A (IB 21088 B)  waits: queue-syncobj          signals: 1
CS B (IB  5856 B)  waits: —                      signals: 1
poll handle 49 (VK_SYNC_WAIT_PENDING, materialização)
CS C (IB  1632 B)  waits: handle 49              signals: 2
wait handle 40/29/30/35 (CPU, infinito)
poll handle 14/16/18/20 (pending)
zero-submit  waits: Y   signals: Z  -> export queue-syncobj 10 -> sync.materialize (espera SINAL)
                                     -> export2 Y -> import merge em 10 -> transfer -> Z
zero-submit  signals: timeline 11:N
threads 741 e 724 esperam Z e 11:N
```

- `chunks=6` com `waits=0` no CS A é o queue-syncobj recebendo o merge do zero-submit anterior
  (`queue_syncobj_wait`) (SOURCE, `radv_amdgpu_cs_submit`).
- O guard de materialização de cada present espera o sinal do último CS da fila: 1,9–2,4 ms por
  frame no ring. **O Quasar sincroniza CPU e GPU a cada present** (CAPTURED; MEASURED no §1).
- Falha: o último CS aceito foi o seq **34156** (CS C, espera o handle 49). O present seguinte
  materializa o handle 10, que naquele instante contém o fence do 34156, e expira em 5,08 s.
- O diag1 não registrava imports de sync_file feitos pelo runtime/wrapper (`vk_drm_syncobj`).
  Portanto **não dá para saber quem sinaliza o handle 49** só com o diag1. O diag3 resolve isso
  (§3.3).

## 3. Instrumentação diag3 (addon sobre 0019)

[Patch e uso](../../../quasar/radv-integration/mesa-26.3-devel/memsync-diag3-20261002/README.md).
Replay **19 + addon, 110 arquivos PASS**; build reproduzível (SO `5f91bad0…`, rebuild idêntico).
Ligado por padrão; `QUASAR_DIAG=0` desliga. Não altera retorno, timeout, feature, PM4 nem shader.

### 3.1 Contadores por processo (linha `STAT_*` a cada 1 s)

| Linha | Conteúdo |
| --- | --- |
| `STAT_VK` | `vkAllocateMemory/vkFreeMemory` por tipo: device, exportável, import opaque, import dma-buf, import AHB, export AHB, host-ptr, WSI; contagem e bytes de alloc/free; bytes vivos |
| `STAT_BO` | BOs do winsys por tipo (alloc/import/userptr/virtual): create/destroy, vivos, bytes; VA viva, pico de VA, VA de 32 bits viva/pico, maior endereço; detectores de lifetime (§3.2); total de CS |
| `STAT_SYNC` | syncobjs vivos; imports/exports de sync_file com tempo máximo e total; timeouts do CPU-wait de 3 s no import; exports recusados; materializações (contagem, máximo, timeouts); zero-submits |
| `STAT_RING` | por ctx/ring: submits, último seq, seq concluído (user fence escrito pela GPU, ou WAIT_CS), CS em voo, idade do CS pendente mais antigo |
| `STAT_SYS` | VmRSS/VmSize/VmSwap/threads do próprio processo, MemAvailable/SwapFree, `/sys/kernel/gpu/proc/<pid>/summary` (BOs vistos pelo kernel e bytes *populated*), PSI de memória, `gpu_info` |

Validação cruzada (MEASURED): no probe de imagem com 256 MiB residentes, o driver conta
78 BOs / 304 374 624 bytes vivos e o kernel reporta `78 buffers, 304377856 bytes` para o mesmo
PID. Na destruição do device sobram 3 BOs (163 840 bytes), o mesmo valor que o probe lê no
`mem_info`. O user fence é escrito pelo sgpu (`done_source=user_fence`).

### 3.2 Lifetime

- Cada BO recebe um ID monotônico; `bo.create`/`bo.destroy` vão para um ring separado de 4096
  eventos (tipo, handle KMS, VA, tamanho, flags, idade, rings pendentes).
- `BO_DESTROY_REFERENCED_BY_PENDING_CS`: BO destruído enquanto um CS ainda pendente o lista na
  BO-list explícita (não global) daquele submit. Cobre os BOs internos do RADV (IB, upload,
  pools). BOs de app na lista global (DXVK usa BDA) não são atribuíveis por CS: para eles só há
  a contagem `destroy_pending` (destruído com qualquer CS em voo), que é normal em DXVK.
- `VA_REUSE_WHILE_PRIOR_WORK_PENDING`: um VA liberado é entregue a outro BO enquanto o trabalho
  submetido antes da liberação ainda está pendente.
- Tabela de 8192 BOs liberados, usada para atribuir um endereço de page fault a um BO vivo ou já
  liberado.

### 3.3 Sync e forense da primeira falha

- Proveniência por handle de syncobj: última operação de escrita (`cs.signal seq=…`,
  `winsys.transfer_from`, `vk.import_sync_file`, `vk.cpu_signal`, `vk.reset`, …).
- **Snapshot de dependências (correção de método, MEASURED):** o runtime reseta os semáforos
  binários logo após o submit, então consultar o handle depois não reflete o fence que o kernel
  capturou. No controle positivo o handle aparece `unmaterialized` com proveniência `vk.reset`.
  Agora, no submit, o fence de cada wait é copiado (`drmSyncobjTransfer`, nunca export de
  sync_file) para um syncobj privado, e a proveniência daquele instante é guardada.
- No primeiro fault (`sync.materialize`, `radv.submit`, `vk.export_sync_file`, page fault, …):
  - tabela dos 16 CS mais recentes por ring, com WAIT_CS de tempo zero, IBs, waits/signals e BO-list;
  - estado do fence de cada dependência do primeiro CS ocupado (`signaled`/`pending`/`none`) e sua origem;
  - reset do contexto (`AMDGPU_CTX_OP_QUERY_STATE2`) e page faults do fd (`SGPU_INFO_GPU_PAGE_FAULTS`);
  - registradores de status permitidos (GRBM_STATUS*, CP_STAT, CP_CPF/CPC_*);
  - contadores e sistema.
- **Pós-falha (thread, 20 s, não bloqueia o app):** a cada 250 ms registra quando o CS pendente
  termina, se as dependências sinalizam, se o kernel marca reset/GUILTY e se surgem page faults
  ou mudanças em `gpu_info`. Tira snapshots de registradores em 0,1/2/8 s e BPMD em 0,5/8 s
  (`QUASAR_DIAG_BPMD=0` desliga o BPMD).

Classificação que a forense permite:

| Assinatura | Interpretação |
| --- | --- |
| dependência `pending`, CP ocioso, sem reset, CS conclui quando a dependência sinaliza | espera de dependência (possível ciclo) |
| dependência `signaled`, CS `busy`, CP ocupado, reset GUILTY depois | hang do job na GPU (TDR do kernel) |
| page fault com endereço num BO liberado/fora de BO | uso após liberação / endereço inválido |
| CS conclui depois de 5 s, sem reset | trabalho longo, não hang permanente |

Controles positivos (MEASURED, `run-diag3-controls-device.sh`): job compute de ~1,2 s →
`STALL ip=1 wait_cs=busy`, `CP_CPC_STATUS=0x80000001`; CS gráfico atrás dele →
`dep_fence=pending at_submit=[last=cs.signal value=10]`. As duas assinaturas são separadas.
Caminho forense/pós-falha validado com fault sintético (`QUASAR_DIAG_SELFTEST_AFTER_CS`):
BPMD de 772 168 bytes, consulta de page fault suportada (`ret=0`).

Regressão diag3 × 0019 (MEASURED): 57 cenas **220/220 idênticas**, triângulo 3/3, opaque,
native-dma, AHB 14/14 e image-memory PASS, nenhum fault falso. O mesmo vale para `diag3-avail`.

## 4. Fatos de kernel e sistema que delimitam as hipóteses

| Fato | Rótulo |
| --- | --- |
| Timeout de job GFX padrão de 5000 ms (`amdgpu_device_get_job_timeout_settings`), compute 20000 ms; o valor efetivo (`lockup_timeout`) não é legível como shell | SOURCE / UNKNOWN |
| No timeout o kernel incrementa `GTO_S`, faz diagnóstico/recuperação; o caminho de reset pode cancelar/completar fences. Não há marca universal de GUILTY demonstrada em todo TDR; consultar contexto separadamente. Page fault incrementa `GPF_S` e grava endereço no anel por fd | SOURCE |
| `gpu_info` mostra contagem desde o último clear, e o sistema zera sozinho (GTO_S=9/GPF_S=4 às 08:4x; 0 às 09:22) | MEASURED |
| `/sys/kernel/gpu/proc/<pid>/summary` dá BOs/bytes/populated por processo, legível sem root | MEASURED |
| sgpu tem *Graphic Memory Reclaim*: swap de BOs de um processo para shmem (`sgpu_swap_ctrl`); BO trocado aparece como bytes não *populated* | SOURCE |
| Perfetto neste build user não ativa eventos `amdgpu/*`, `gpu_scheduler/*` (unknown) nem `dma_fence` (failed); só `gpu_mem_total` | MEASURED |
| Sem root agora (`su` ausente), sem `dmesg` | MEASURED |
| O guard de materialização usa `WAIT_FOR_SUBMIT` no wait binário, que espera o **sinal**; `WAIT_AVAILABLE` (só existência) é suportado: o próprio Quasar o usa nos waits `pending=1` do ring do Cuphead | SOURCE / CAPTURED |
| JimVulkan trocou os dois guards por `WAIT_AVAILABLE` em 22/09 (`56c6729`); o Quasar herdou o `b14b877` (17/09) | SOURCE |
| Quasar envia chunk FENCE em GFX; JimVulkan omite por padrão e declara captura vendor sem FENCE. O BO participa de validação/GART; o bind/flush é condicional, não obrigatório em todo submit | SOURCE |
| `sync_has_sync_file` do Quasar é a versão upstream (exporta antes de checar materialização), mas só roda em syncobj sem timeline, o que não é o caso no 940 | SOURCE / INFERRED |

## 5. Hipóteses

| # | Hipótese | Estado | Evidência | O que o diag3 no jogo decide |
| --- | --- | --- | --- | --- |
| 1 | Pressão real de RAM | OPEN | pico de memória na carga; vários stalls persistem com MemAvailable ~4 GB; sem kill demonstrado do PID como primeiro erro | comparar mesma carga com Samsung; separar pressão prévia de memória durante stall |
| 2 | Esgotamento/fragmentação de heap | OPEN | pool BCn corrigido (0019); heaps sem medida no jogo | `STAT_VK`/`STAT_BO` por tipo; falha de alocação aparece como fault |
| 3 | Esgotamento de GPU VA | OPEN | VA de 32 bits já foi defeito (0018) | `va_high`, `va32_high`, `va_max_end` |
| 4 | BO leak | OPEN; não sustentado como leak monotônico nas janelas capturadas | pico cai para ~2,6 GB, BOs constantes em vários TDRs | reprodução da mesma carga e medição de ciclos, não só pico de loading |
| 5 | Lifetime incorreto de recurso | OPEN | — | `BO_DESTROY_REFERENCED_BY_PENDING_CS`, page fault mapeado para BO liberado |
| 6 | BO reutilizado antes do fence | REJECTED para os caches de IB (SOURCE); OPEN para o resto | caches mortos | `VA_REUSE_WHILE_PRIOR_WORK_PENDING` |
| 7 | Lifetime de import/export | OPEN | dma-buf estrangeiro já recusado (0017) | contadores de import, `bo.destroy` de imports |
| 8 | Lifetime de dma-buf/AHB | OPEN | AHB 14/14 nativo | idem, tipos AHB/dma-buf |
| 9 | Fence/syncobj perdido ou materializado errado | guard bloqueante PROVEN; perda/ciclo OPEN | avail evita esse guard esperar conclusão, mas TDR permanece; há STALL waits=0/qwait=0 | `winsys.import_sync_file` pode ser merge da própria fila, não prova origem externa ou fence permanentemente perdido |
| 10 | VM/mapping/residency | OPEN | GMR existe; buffers todos populated em snapshot de failure e GPF=0 não provam causa GMR nem excluem eventos anteriores | A/B do user fence + reset observado; não inferir proprietário pelo CP global |
| 11 | Corrupção de descriptor/resource levando a hang | OPEN | corrupção visual constante relatada | hang com dependência `signaled` + CP ocupado + reset GUILTY, ou page fault |

Não há base para chamar a pressão de memória de leak, nem para atribuir o hang a 32 bits, BCn,
descriptor buffer ou memória importada: o GTA falhou com `descriptorBuffer=0` e opaque
(CAPTURED, 2026-10-01).

## 6. Matriz A/B

| Experimento | Quasar 0019/diag3 | Samsung | diag3-avail | Estado |
| --- | --- | --- | --- | --- |
| Present após dispatch de 800 ms: duração da chamada | 795–799 ms (6/6) | 0,02–0,05 ms (6/6) | 0,09–0,20 ms (6/6) | MEASURED |
| CS compute de 1,2 s + CS gráfico dependente | STALL executando + STALL dependência | PASS (sem diag) | — | MEASURED |
| 57 cenas, triângulo, AHB, opaque, native-dma, image-memory | 220/220 = 0019, PASS | (referência 210/220 do 0019) | 220/220 = diag3, PASS | MEASURED |
| Cuphead | diag3 puro NOT TESTED | controle equivalente NOT TESTED | stalls/TDRs, GTO total 108 em três sessões | TESTED / FAIL para avail |
| GTA SA, idem | — | — | — | NOT TESTED |

UF0 no Cuphead: **FAIL**, PID23037, GTO 108→133 na janela sampler, 134 no arquivo privado
puxado depois. Primeiro STALL seq34879 sem waits/qwait e reset=0; seguinte já reset=1.
RESET decorre da mudança do contador global desde a criação do contexto (SOURCE);
GUILTY é outro bit, não marcado nas consultas (MEASURED). Isso confirma recuperação de GPU,
não determina qual job causou o primeiro timeout. [Detalhes §7](../../../data/devices/SM-S926B/2026-10-02-cuphead-memsync-08/RESULTS.md).

## 7. Reprodução

No aparelho (uid 2000), já instalados em `/data/local/tmp`:

```sh
sh run-diag3-regression-device.sh <dir-novo-com-vulkan.quasar.so>
sh run-diag3-controls-device.sh <dir-novo> <diag3.so> <diag3-avail.so>
```

Sessão de jogo (PC):

```bash
python quasar/scripts/memsync.py start --label <rotulo> --duration 2400
```

Jogar no Ludashi com o ICD escolhido (Quasar-v0.1.9-diag3, Samsung ou Quasar-v0.1.9-diag3-avail),
mesma configuração, e depois:

```bash
python quasar/scripts/memsync.py collect --label <rotulo>
```

`collect` para o amostrador e writers próprios, puxa amostras, logcat e arquivos do addon (via `run-as`), e gera
`summary.json` com série temporal, primeira falha, forense e pistas. Os logs brutos ficam em
`quasar/build-memsync-capture-<rotulo>/` (ignorado: contêm logs de outros apps).

Scripts: [`memsync-sampler-device.sh`](../../../quasar/scripts/memsync-sampler-device.sh),
[`memsync.py`](../../../quasar/scripts/memsync.py),
[`run-diag3-regression-device.sh`](../../../quasar/scripts/run-diag3-regression-device.sh),
[`run-diag3-controls-device.sh`](../../../quasar/scripts/run-diag3-controls-device.sh),
[`vk-stall-probe.c`](../../../quasar/tools/vk-stall-probe.c) + [`stall.comp`](../../../quasar/tests/diag3/stall.comp).

## 8. Próximo experimento (só pela evidência)

O teste avail no Cuphead já ocorreu e não resolve os hangs. Não exigir que o kernel marque
GUILTY em todo TDR nem atribuir o hang a outro processo sem consulta/trace.

1. **UF0 já FAIL no Cuphead**, não repetir como pendente. UF1 no mesmo gameplay é controle
   de telemetria equivalente ainda pendente; ambos entregues. Reset foi capturado sem GUILTY,
   portanto a tarefa agora é atribuir o primeiro CS sem waits e a carga anterior ao primeiro
   TDR. Dependência/reset posteriores não localizam a causa inicial.
2. Samsung na mesma carga com sampler, se disponível. Menus e gameplay não são controles
   equivalentes. GTA ainda precisa de execução diag3/4 específica.
3. Preservar corrupção visual como problema separado. Não mudar DCC, wave size, runtime,
   BCn, descriptorBuffer ou outras variáveis junto com este A/B.

Snapshot sem parar a captura contínua:

```bash
python quasar/scripts/memsync.py snapshot --label <novo> --source-label <rotulo-original>
python quasar/scripts/analyze-memsync-sessions.py <capture-dir> <novo-json>
```

Análise é correlação de deltas globais e contadores por PID, não atribuição de culpa.

## 9. Limites

- Sem root, não há ftrace/dmesg nem fence do kernel por ring; o BPMD por userptr traz só
  registradores (sem pacotes RING/BO).
- `gpu_info` é zerado pelo sistema; vale só como delta numa série amostrada.
- A build diag3 tem custo de CPU (locks, linhas STAT) e não serve para FPS.
- Snapshot de dependências cria syncobjs privados e faz transfer; a instrumentação não é
  literalmente só leitura/custo zero. Zero alertas de lifetime tem cobertura limitada.
- CP/status é global; `waits=0 qwait=0` não exclui dependências implícitas do scheduler.
- Capturas não são atômicas; ausência de arquivo privado após relançamento não é ausência
  de logger. O coletor usa writers persistentes e rejeita erros de cat como logs.
- O logcat pode rotacionar; por isso há arquivo por processo (`QUASAR_DIAG_DIR` > `TMPDIR` > `HOME`)
  e dois `logcat -f` persistentes durante a sessão.
