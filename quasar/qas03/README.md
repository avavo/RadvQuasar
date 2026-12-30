# QAS-03 — Memory Bandwidth Optimization Engine

QAS-03 adds read-only memory activity intelligence to the Quasar 0.5.1 tree.
It consumes opt-in RADV samples of the AMDGPU cumulative bytes-moved and
eviction counters, plus VRAM/GTT usage. The counters are device-wide and do
not provide per-process traffic, read/write separation, cache hit/miss rates,
or a direct measurement of DRAM bandwidth. A zero returned by the DRM query
can mean either no activity or an unsupported counter; it is not proof of zero
traffic.

## RADV collection

Set `RADV_XCLIPSE_BANDWIDTH_TRACE=1` (or Android property
`debug.radv_xclipse_bandwidth_trace=1`) to emit one `QAS03_SAMPLE` record at
most every 10 seconds from the existing queue-submit memory tick. Collection
is read-only and disabled by default. Each record includes the monotonic
sample timestamp, cumulative bytes moved and evictions, heap usage, and
process allocation counters.

## Analysis

Run with `PYTHONPATH=quasar python3 -m qas03.cli /path/to/radv.log`.
Optional `--vram-budget-bytes` and `--gtt-budget-bytes` allow occupancy ratios
to be calculated. `--thermal-json` accepts a QAS-01 telemetry snapshot.

The analyzer does not infer cache behavior or access locality from allocation
lifetimes. It does not rewrite shaders, reorder memory operations, change
Vulkan semantics, alter clock/voltage settings, or automatically select a
lossy texture profile. Recommendations are advisory and never applied.

## Validation boundary

Python unit tests cover parsing, counter deltas, pressure thresholds, thermal
unknown-state handling, and counter resets. The Mesa/RADV C change requires a
full Meson build and Android/device validation before it can be considered
release validated.
