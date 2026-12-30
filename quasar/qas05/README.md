# QAS-05 — GPU Workload Intelligence & Adaptive Performance Engine

## Scope implemented

This release adds a host-side, evidence-weighted workload classifier, bottleneck evidence report, provenance-preserving telemetry envelope, advisory adaptive controller, strategy opt-out, thermal fail-safe adapter gate, and a profiler that summarizes only caller-supplied frame-time samples.

## Classification safety

GPU-bound, memory-bound, shader-bound, CPU-submission-bound and transfer-bound classifications require corroborating inputs. Compute-heavy and graphics-heavy are workload-shape labels based on supplied dispatch/draw counts, not claims of hardware saturation. Multiple supported labels yield MIXED_WORKLOAD; insufficient evidence yields UNKNOWN.

## Integration status

QAS-01..04 reports are accepted as opaque source records; their values are not silently reinterpreted. QAS-05 does not yet have native RADV command-buffer/workload hooks. QAS-04 remains PARTIAL_IMPLEMENTATION: its resource pool is host-side, and the QAS-02 cache/scheduler are not wired to native RADV cache/compile queues. No GPU optimization is automatically applied and no performance gain is claimed.

## Safety

All proposals are advisory by default. Applying requires explicit opt-in, a registered adapter and normal thermal state. Unknown/hot thermal state fails closed. No Vulkan synchronization, shader semantics, clocks, voltage, or kernel limits are modified.

## Validation limitations

Host Python tests and syntax checks are available. Full Mesa/RADV Meson build, Android ARM64 NDK build, Vulkan CTS, and physical Exynos 2400/Xclipse 940 measurements are not performed in this environment.
