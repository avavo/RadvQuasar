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
| maxPerStageResources | 4294967295 | 8388606 | Descriptor resource limit; it does not reserve this many resources. |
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

## Change and validation

RADV now retains the fragment stage's inline push-constant registers when an
update changes no dword consumed by that bound fragment shader. Shaders needing
an upload pointer and unknown bindings retain the conservative invalidation path.
The host regression test checks overlapping, partial and high-word updates and
10,000 deterministic randomized updates. The change may reduce redundant PM4
emission in workloads with changing vertex constants and stable fragment
constants. It has not been measured on a device and no FPS gain is claimed.

For a useful A/B test, repeat all profiles in alternating driver order and
record the app version, driver package hashes, device, median and P95 GPU times,
and temperatures. Check rendered output and run a separate game benchmark
with CPU recording and GPU frame timings. Keep device protections unchanged.
