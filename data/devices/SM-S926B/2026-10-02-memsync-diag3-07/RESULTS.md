# diag3: telemetria de memória/VA/lifetime/sync, controles A/B e estudo JimVulkan

Checkpoint dos controles **antes do gameplay**, preservado. Capturas posteriores:
[Cuphead diag3-avail e diag4 A/B](../2026-10-02-cuphead-memsync-08/RESULTS.md).
NOT TESTED abaixo descreve somente aquele checkpoint, não o estado atual do Cuphead avail.

Data: 2026-10-02. SM-S926B / Xclipse 940, Android 16 (`S926BXXSHDZH3`), ADB uid 2000, sem root
(`su` ausente, `dmesg` negado). Mesa `26.3.0-devel` `e1f3f372` + **0001–0019**. Addon **diag3**
fora da série de produção. Documentos:
[memória/sync](../../../../archive/documentation/investigations/memory-sync-investigation.md) ·
[JimVulkan × Quasar](../../../../docs/references/jimvulkan-xclipse-comparison.md) ·
[portabilidade 530/920](../../../../docs/references/xclipse-530-920-portability-map.md).

## Resultado e classificação

| Item | Resultado |
| --- | --- |
| Present (submit vazio com wait) após dispatch de ~800 ms: chamada bloqueia? | **PROVEN**: Quasar 795–799 ms (6/6); Samsung 0,02–0,05 ms (6/6); diag3-avail 0,09–0,20 ms (6/6) |
| Espera interna de materialização no mesmo cenário | diag3 794 521 µs; avail 9 µs (contador `STAT_SYNC`) |
| Ponto da falha do Cuphead (diag1) é esse guard | **SUPPORTED** (CAPTURED 2026-10-01: `sync.materialize` ETIME 5,08 s → DEVICE_LOST) |
| Causa de o CS 34156 não terminar em 5 s | **OPEN** (precisa do jogo com diag3) |
| Caches de IB/upload reutilizando BO antes do fence | **REJECTED** no Quasar (SOURCE: os dois caches são código morto) |
| Leak de BO / falta de RAM no jogo | **OPEN**, não medido nesta rodada |
| diag3 × 0019: 57 cenas | **220/220 idênticas**; triângulo 3/3; opaque/native-dma PASS; AHB 14/14; image-memory PASS; 0 faults falsos |
| diag3-avail × diag3: 57 cenas | 220/220 idênticas; mesmos probes PASS |
| Contadores de BO do driver × kernel (`/sys/kernel/gpu/proc/<pid>/summary`) | iguais: 78 BOs, 304 374 624 × 304 377 856 bytes |
| Controle positivo de classificação | job executando (`CP_CPC_STATUS=0x80000001`, `wait_cs=busy`) × CS atrás de dependência (`dep_fence=pending`, origem `cs.signal value=10`) |
| Cuphead/GTA com diag3 e controles Samsung | **NOT TESTED** (pacotes e amostrador prontos) |

## 1. Build e pacotes

[Manifesto](manifest/build-manifest.json). Replay **19 patches + addon diag3, 110 arquivos PASS**
([json](manifest/diag3-replay.json)); base 0019 pura conferida antes ([json](manifest/production-0019-replay.json)).
Build sem warnings. Reprodutível: o diag3 recompilado depois de reverter o delta avail deu o
mesmo SO stripped.

| Artefato | SHA-256 |
| --- | --- |
| `AMD_RADV_Quasar_v0.1.9-diag3.zip` (4 195 919 B), ID `Quasar-v0.1.9-diag3` | `8dedb36ffa1d7082cc5f2d5e8d43fed5e09f9a2ffc9686bdc9829a4bebb752da` |
| SO diag3 (18 301 184 B) | `5f91bad0d93e939750850dc766d544a135963b4caf8405f8480c12d5f0160eee` |
| `AMD_RADV_Quasar_v0.1.9-diag3-avail.zip` (4 196 154 B), ID `Quasar-v0.1.9-diag3-avail` | `80caba6c3a3915d4d85d42bff67474899f94d735619df69900d7634ba2b86d1f` |
| SO diag3-avail (18 301 328 B) | `84e38629c62329a7aa9fe5b5f156abd0cd2b69378840c8552827026c4c9b76b8` |

Os dois ZIPs estão em `/sdcard/Download/` (hash remoto conferido) e em `C:/Users/usuario/Downloads/`.
Nenhum foi importado nem selecionado no Ludashi. Dependências ELF iguais às do 0019.

## 2. Regressão

`run-diag3-regression-device.sh` em diretório novo, uid 2000. Logs:
[diag3](regression-diag3/regression/) · [diag3-avail](regression-avail/regression/).
Saídas `.bin` só como hash ([regression-output-hashes.json](regression-output-hashes.json)); os
binários ficam em `quasar/build-memsync-diag3-20261002/regression-bins/` (ignorado).

```text
scenes_0019_vs_diag3 same=220 diff=0 missing=0 diag3_outputs=220 diag_faults=0
```

## 3. Controles

`run-diag3-controls-device.sh` ([logs](native/controls/)), com
[`vk-stall-probe.c`](../../../../quasar/tools/vk-stall-probe.c) e
[`stall.comp`](../../../../quasar/tests/diag3/stall.comp). Tudo abaixo do timeout GFX de 5 s;
nenhum reset de GPU foi provocado.

- `stall-*`: compute de ~1,2 s na fila compute sinalizando S + CS mínimo na fila gráfica esperando S.
  O diag3 emite `STALL ip=1 … wait_cs=busy` e `STALL ip=0 … waits=1` com
  `dep_fence=pending at_submit=[last=cs.signal value=10]`.
- `zero-*`: dispatch de ~800 ms na fila gráfica e depois `vkQueueSubmit` sem command buffers
  (wait S, signal T). [Resumo](native/controls/zero-summary.txt).
- `selftest-diag3`: fault sintético após 20 CS. A forense e o pós-falha rodam: tabela de CS,
  reset 0x0, page-fault query `ret=0`, registradores, BPMD de 772 168 bytes.

Método corrigido durante a rodada: a primeira versão consultava o handle do semáforo depois do
submit e via `unmaterialized` (`vk.reset`), porque o runtime reseta semáforos binários. A versão
final copia o fence de cada dependência no momento do submit.

## 4. Kernel e sistema

[snapshot sysfs](kernel/sysfs-snapshot.txt) · [teste perfetto](kernel/perfetto-ftrace-test.txt)
([config](kernel/perfetto-ftrace-test.cfg)).

- Perfetto (user build): eventos `amdgpu/*` e `gpu_scheduler/*` aparecem como
  `unknown_ftrace_events`, `dma_fence_signaled` como `failed`; só `gpu_mem_total` grava.
- `/sys/kernel/gpu/gpu_info` (`system:system`, rw-rw-r--) passou de `GHG_S 13, GPF_S 4, GTO_S 9`
  às 08:4x para zeros às 09:22; mtime 09:03. Leitura: contadores desde o último clear, que o
  sistema faz sozinho.
- `/sys/kernel/gpu/proc/<pid>/summary` e `mem_info` são legíveis sem root.
- Fonte do kernel: timeout GFX padrão 5000 ms; HQM `GTO_S`/`GPF_S`; anel de page faults por fd
  (`SGPU_INFO_GPU_PAGE_FAULTS`); BPMD userptr (`SGPU_INFO_BPMD`); GMR swap.

## 5. Amostrador em andamento

`memsync.py start --label ab-20261002 --duration 14400` iniciado às 09:43 (PID do amostrador
30640) com dois `logcat -f` persistentes em `/data/local/tmp/memsync-ab-20261002/`. Até o
fechamento desta entrada: **0 amostras de processo de jogo** (nenhum jogo rodou). Coleta:
`python quasar/scripts/memsync.py collect --label ab-20261002`.

## 6. Testes de host

`quasar/tests/test_memsync_summary.py` (3) + os conjuntos mantidos (`test_gta_diag_summary`,
`test_winlator_summary`, `test_diag_logger_verifier`, `test_verify_0018`): **26 PASS**. Os
`*_evidence.py` legados falham numa varredura completa por importação relativa e por hashes de
arquivo com `core.autocrlf=true`; não fazem parte do conjunto mantido e não usam os arquivos
alterados aqui.

## 7. Próximo passo

Ver §8 do [documento de investigação](../../../../archive/documentation/investigations/memory-sync-investigation.md#8-próximo-experimento-só-pela-evidência).
Primeiro, Cuphead e GTA com diag3 e o mesmo jogo com o driver Samsung. Só depois o A/B diag3-avail.
