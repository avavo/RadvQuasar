# ADPF reporting off the presentation path — Quasar v0.4.9N

## Changes

Before this change, `vk_xclipse_adpf_frame()` called
`APerformanceHint_reportActualWorkDuration()` synchronously while holding
`adpf_mtx`. The same mutex protects presentation pacing, so a slow Android
service call could delay the thread submitting work to the GPU.

In v0.4.9N, the presentation thread calculates the frame interval, enqueues it
in a bounded 16-entry queue and signals the existing worker. The worker calls
`reportActualWorkDuration()` outside the mutex. When the service falls behind
and the queue fills, the oldest report is dropped so measurements stay recent.
The worker also calls `APerformanceHint_setThreads()` outside the mutex.

If the worker cannot be created, the previous synchronous path remains as a
fallback so ADPF continues to function.

The first session now contains only the presentation thread. The initial scan
of busy threads in `/proc/self/task` runs on the worker; later scans remain
spaced one second apart. This removes up to 512 `stat` file reads from the
first presentation.

A counter protects the session while external calls run outside the mutex.
`vk_xclipse_adpf_disable_inferred()` waits for these calls before closing the
session, and device destruction waits for the worker to finish.

## Validation and limits

The Android ARM64 driver was rebuilt with ThinLTO. The build compiled the C
paths and linked the queue header. The queue is bounded and discards old
samples first; `EPIPE` still stops the worker. Loading the ADPF service and
creating the initial session remain synchronous on the first presentation.

No latency/FPS comparison or game test was run because no ADB device was
connected. The change removes synchronous work from the presentation path by
construction, but its on-device gain remains unmeasured. Shader compiler
output, shader binaries and pipeline cache identity are unchanged.
