# diag3 — telemetria de memória/VA/lifetime/sync sobre 0019

Addon separado sobre Mesa `e1f3f372` + **0001–0019**. Não é o patch 0020 e não entra na série
de produção. Inclui o recorder do diag1/diag2 e acrescenta:

- `src/util/quasar_diag.{c,h}`:
  - ring de 2048 eventos e ring de lifetime de 4096;
  - arquivo por processo em `QUASAR_DIAG_DIR`, senão `TMPDIR`, senão `HOME`;
  - hook de forense, proveniência de syncobj e contadores de memória Vulkan e de sync.
- `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_diag.{c,h}`:
  - registro de winsys/ctx/BO/CS;
  - thread STAT de 1 Hz (contadores, rings, sistema, page faults);
  - detector de STALL (CS pendente há mais de 2 s);
  - forense no primeiro fault e watcher pós-falha de 20 s;
  - snapshot do fence de cada dependência no submit.
- Hooks em `radv_amdgpu_{winsys,cs,bo}.c`, `radv_device_memory.{c,h}`, `ac_linux_drm.c` e
  `vk_drm_syncobj.c`.

Tudo é leitura: WAIT_CS e waits de syncobj com tempo zero, `CTX_OP_QUERY_STATE2`,
`SGPU_INFO_GPU_PAGE_FAULTS`, registradores permitidos e, só depois de um fault, o BPMD que o
próprio kernel tira num timeout. Nenhum export de sync_file, timeout, feature, PM4 ou resultado
de submit muda.

| Variável | Padrão | Efeito |
| --- | --- | --- |
| `QUASAR_DIAG` | ligado | `0` desliga tudo |
| `QUASAR_DIAG_DIR` | — | diretório do arquivo por processo |
| `QUASAR_DIAG_STAT_MS` | 1000 | período das linhas STAT (`0` desliga a thread) |
| `QUASAR_DIAG_STALL_MS` | 2000 | idade mínima para reportar STALL |
| `QUASAR_DIAG_POSTMORTEM_MS` | 20000 | duração do watcher pós-falha |
| `QUASAR_DIAG_BPMD` | ligado | `0` não tira BPMD pós-falha |
| `QUASAR_DIAG_SELFTEST_AFTER_CS` | — | só validação: fault sintético após N CS |

```sh
git apply --check <series>/memsync-diag3-20261002/diagnostic-trace.patch
git apply <series>/memsync-diag3-20261002/diagnostic-trace.patch
python <Quasar>/quasar/scripts/verify-diag-addon.py <mesa> <fresh.json> --addon diag3
ninja -C <build> src/amd/vulkan/libvulkan_radeon.so
```

Replay **19 + diag3, 110 arquivos PASS**. SO stripped `5f91bad0…`, reproduzível.

## Variante A/B `avail-ab.patch` (aplicar sobre o diag3)

Troca o wait dos dois guards de materialização (`ac_drm_syncobj_wait_materialized` e o guard de
export em `vk_drm_syncobj_export_sync_file`) de `WAIT_FOR_SUBMIT`, que espera o sinal, para
`WAIT_FOR_SUBMIT | WAIT_AVAILABLE`, que espera o fence existir. Vem de
[JimVulkan/radv-xclipse `56c6729`](https://github.com/JimVulkan/radv-xclipse) (MIT), com
atribuição no comentário. Identidade `READY version=diag3-avail`. **É experimento de uma
variável, não fix**: só usar depois da captura do jogo com o diag3. SO `84e38629…`.

Evidência, regressão e controles:
[`2026-10-02-memsync-diag3-07`](../../../../data/devices/SM-S926B/2026-10-02-memsync-diag3-07/RESULTS.md).
