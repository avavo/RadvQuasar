# diag8-hangsplit — dump do IB/BPMD no STALL e separação dos efeitos de `RADV_DEBUG=hang`

**Diagnóstico, não fix.** Addon sobre o diag7-split:

- produção 0001–0022;
- `memsync-diag3-20261002/diagnostic-trace.patch`;
- `memsync-diag5-20261002/progress-observer.patch`;
- `submit-batching-20261002/split-only.patch`;
- e por fim `diag8-hangsplit.patch`.

O banner é `READY version=diag8-hangsplit`.

## O que acrescenta

- **No primeiro STALL (~2 s, antes do timeout do kernel) e no FORENSIC:**
  - dump do preâmbulo e do IB travado (`STALL_IB_DW`, `STALL_OPS`);
  - cada `WAIT_REG_MEM`, `RELEASE_MEM` e `WRITE_DATA` com o valor atual em memória
    (`STALL_PKT … now=`);
  - um BPMD do kernel com `CP_RB0_RPTR/WPTR`, `CP_BUSY_STAT`, GCR, UTCL1 e RLC.
  - Desligar com `QUASAR_DIAG_IB_DUMP=0` / `QUASAR_DIAG_BPMD_STALL=0`.
- **Knobs** (só pci `0x73a0` com `QUASAR_DIAG` ligado; o logcat confirma com uma linha
  `DIAG8_CONTROL`):
  - `QUASAR_DIAG_WAIT_IDLE=1`: espera ociosa da CPU depois de cada CS (timeout de 1 s; se
    vence, só registra);
  - `QUASAR_DIAG_HANG_NOWAIT=1` e `QUASAR_DIAG_HANG_NOSYNC=1`: com `RADV_DEBUG=hang`, deixam
    só os breadcrumbs;
  - `QUASAR_DIAG_FULL_FLUSH_PREAMBLE=1`: flush completo no preâmbulo.

## Resultados (SM-S721B, GTA SA no GameNative)

| Execução | Resultado |
| --- | --- |
| diag7, sem variáveis (single-CS) | DEVICE_LOST aos ~31 s |
| diag7 + `RADV_DEBUG=hang` | PASS: 4 min sem hang |
| diag7 + `RADV_DEBUG=syncshaders` | PASS: 4,5 min, 0 STALL |
| diag8, sem variáveis | DEVICE_LOST aos ~54 s, com dump completo do IB/BPMD |
| diag8 + `QUASAR_DIAG_WAIT_IDLE=1` | 14 travamentos de 5–10 s, cada um liberado pelo timeout + reset do kernel (GTO 4→18); não é fix |

Os dumps filtrados (só linhas `QUASAR_DIAG` do processo do jogo) estão em
[`data/devices/SM-S721B/2026-10-03-gtasa-hang/`](../../../../data/devices/SM-S721B/2026-10-03-gtasa-hang/RESULTS.md).
Interpretação: [gpu-hang-hipotesis-20261003.md](../../../docs/gpu-hang-hipotesis-20261003.md).
