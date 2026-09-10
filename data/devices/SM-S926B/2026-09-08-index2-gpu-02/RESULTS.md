# Local invocation failure, no GPU submit

Runner exited1 at Resolve-Path before identity/push/submit because ReferenceSpirv
was mistakenly data/devices/SM-S926B/2026-09-08/index2-host-01/add-1.spv.
The correct path is data/devices/SM-S926B/2026-09-08-index2-host-01/add-1.spv.
This directory was already created; it was preserved. Corrected invocation used
fresh report index2-gpu-03 and remote radv_idx2_gpu_20260908_03. No GPU retry or
encoding change was involved.
