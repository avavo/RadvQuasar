# Ludashi 5.0 Hotfix graphics review

## Feature and limit comparison

The supplied Quasar 0.5.8 screenshot reports sparse binding, buffer and 2D/3D
image residency, and aliased residency. Sparse residency for 2, 4, 8 and 16
samples is not advertised. These are separate features from ordinary MSAA and
`variableMultisampleRate`. RADV's sparse format path currently excludes
multisampled sparse images. Enabling the feature bits alone would be incorrect.
See the [Vulkan feature definitions](https://docs.vulkan.org/spec/latest/chapters/features.html)
and [sparse resource rules](https://docs.vulkan.org/spec/latest/chapters/sparsemem.html).

The comparison screenshot does not show the driver names above columns A and B.
Column B matches the values in the current RADV source, so B is likely Quasar.
Confirm the selection in the app before treating that identification as certain.

| Limit | A | B | Interpretation |
| --- | ---: | ---: | --- |
| maxComputeSharedMemorySize | 32768 | 65536 | B advertises 64 KiB per workgroup. Validate large shared-memory shaders on the device. |
| maxComputeWorkGroupCount X | 65535 | 4294967295 | B advertises a much larger X dispatch limit. This is not a throughput figure. |
| maxPerStageResources | 4294967295 | 8388606 | Descriptor resource limit. It does not reserve this many resources. |
| maxPushConstantsSize | 128 | 256 | B advertises 256 bytes. |
| maxSamplerAllocationCount | 1048576 | 65536 | A lower sampler count can matter for applications creating many samplers. |
| maxTexelBufferElements | 4294967295 | 536870912 | Element limits depend on format and buffer size. |
| maxVertexInputAttributes | 64 | 32 | B matches the RADV attribute limit. |

The limits do not establish correctness for extreme workloads. A Vulkan feature
report is not a conformance test. The [Vulkan limits reference](https://docs.vulkan.org/refpages/latest/refpages/source/VkPhysicalDeviceLimits.html)
defines each limit.

## Cube results

These are the saved values in the supplied screenshot. Each cell contains the
GPU-time-derived FPS displayed by the app.

| Driver | Geometry | Shading | Balanced |
| --- | ---: | ---: | ---: |
| System | 1267.4 | 3367.0 | 2173.9 |
| Quasar 0.4.9T | 1763.7 | 1555.2 | 2028.4 |
| Quasar 0.5.8 | 1798.6 | 1567.4 | 2000.0 |
| RADV test | 1385.0 | 1626.0 | 2132.2 |

Relative to 0.4.9T, 0.5.8 is +2.0% in geometry, +0.8% in shading and -1.4% in
balanced. Relative to System, 0.5.8 is +41.9%, -53.4% and -8.0%, respectively.
These single saved results do not establish repeatability or game performance.

The [Ludashi 5.0 Hotfix source](https://github.com/StevenMXZ/Winlator-Ludashi/blob/94a4009f599ad56b930f7380529e54362e372096/app/src/main/cpp/winlator/labs_cube.c)
uses GPU timestamps around a 640 by 640 render pass, 32 warmup frames and 140
measured frames per profile. It displays the inverse median GPU time. Command
recording, submission, queue-idle waits and pacing are outside that interval.
The [fragment shader](https://github.com/StevenMXZ/Winlator-Ludashi/blob/94a4009f599ad56b930f7380529e54362e372096/app/src/main/cpp/winlator/labs_cube.frag)
uses a runtime-controlled loop. The large System shading advantage warrants
repeated runs and image comparison. The screenshot alone cannot distinguish
shader compilation, clock behavior, timestamp behavior or rendering differences.

## Changes and validation

The rc14 driver skips recalculating the viewport transform when all requested
slots were previously recorded with identical values. Changed slots are
recorded without a second comparison. Pipeline-provided viewport state retains
its original comparison path.

On the S24+ Xclipse 940, repeated and changed viewport readbacks matched rc9
and the system probe. Eight alternating pairs of 2,500 frames used three
frames in flight and four viewport updates per frame. The median paired
recording-thread CPU time changed by -4.39% for repeated values and -2.71%
for changing values. The ranges were -17.41% to +10.74% and -46.87% to +31.06%,
respectively. Six of eight repeated-value pairs and five of eight changing-value
pairs were faster. These noisy microbenchmarks do not establish a game FPS gain.
The [benchmark record](../../data/devices/SM-S926B/2026-12-28-ludashi-graphics/benchmark-rc9-rc11.json)
includes per-run medians and P95 values.

Earlier candidates retained fragment push-constant registers when only other
stages' inline values changed. A short run suggested a benefit, but a longer
nine-round comparison did not reproduce it. The default path was restored.
The changing-constant test measured +0.94% recording-thread CPU time and +1.81%
GPU time for rc11 versus rc9. The rc11 readback matched the system for the two
tested images.

An independent offscreen harness reproduced the Ludashi draw counts and
shader workload using separately compiled upstream shaders. Six alternating
runs gave median shading GPU times of 0.71624 ms for rc9, 0.71725 ms for rc12,
0.71881 ms for rc13 and 0.43481 ms for System. The rc13 FP32 contraction
experiment respected NoContraction in the probe but did not close the shading
gap. It was reverted for rc14. Forcing wave32 or disabling loop unrolling also
showed no consistent benefit. The rc13 cube readback differed from System by
zero geometry pixels, four shading pixels and one balanced pixel out of
409,600 per profile. These checks cover the synthetic cube only.

The [raw summaries](../../data/devices/SM-S926B/2026-12-28-ludashi-graphics/cube-reproduction.json)
record the tested variants. A read-only SGPU residency counter reported
252000 kHz in sampled runs. It does not establish instantaneous frequency.
Clocks were not locked and thermal protections were unchanged. The system
shading advantage remains unresolved. RE3 memory, reboot stability and game
FPS have not been validated on rc14.

## Reproduction

Compile `quasar/tests/vk-viewport-probe.c` and
`quasar/tests/vk-inline-fragment-bench.c` with the Android NDK and
`mesa/include`. Compile the inline-fragment-state vertex and fragment shaders
with glslang for Vulkan 1.1. Stage the benchmark as `bench`, the SPIR-V files
as `inline-fragment-state.vert.spv` and `inline-fragment-state.frag.spv`,
and the libraries as `rc9.so` and `rc14.so` in a new
`/data/local/tmp/quasar-inline-<10 hex digits>` directory. Run
`quasar/scripts/run-inline-fragment-bench.py` with `--serial`, `--remote`,
`--output`, `--drivers rc9 rc14` and `--mode viewport` or
`--mode viewport-change`. The probe compares readbacks after repeated and
changed viewports.

To reproduce the cube comparison, compile
`quasar/tests/vk-ludashi-cube-image.c` and supply the linked upstream
`labs_cube.vert` and `labs_cube.frag` compiled as
`ludashi-cube.vert.spv` and `ludashi-cube.frag.spv`. This independent
harness approximates the app's pipeline setup.
