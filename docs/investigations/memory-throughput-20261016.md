# Memory pressure, command buffers and upload throughput

The v0.4.4 candidate addresses allocation limits, retained command-buffer upload
storage and native workload throughput. The reported target is RE2 DX12 through
the latest Quasar and the user's Winlator configuration on an 8 GB device. The
connected SM-S926B has 12 GB; the reported 8 GB crash has not been reproduced or
certified fixed on that device class.

## Command-buffer changes

v0.4.3 already removed a duplicate acceleration-structure tracking-set
initialization and repaired cleanup during command-buffer creation failure.
Those fixes do not establish that the reported game texture/material defects
were caused by command-buffer state.

The new reset path releases the current upload allocation when
`VK_COMMAND_BUFFER_RESET_RELEASE_RESOURCES_BIT` is requested. It also discards
upload arenas larger than 1 MiB when resetting on the smaller physical-RAM
class, or under memory pressure. The command buffer must already be safe to
reset under Vulkan's external synchronization rules. Small arenas retain the
ordinary fast reuse path.

The memory control records 16,384 BC7 uploads without submitting them, resets
the command buffer, records an empty executable buffer and requests release.
The intermediate recording matters: Mesa's common runtime skips the driver
reset callback for an already INITIAL command buffer. The control then uploads
and destroys 48 separate 2048x2048 BC4/BC5/BC6H/BC7 textures over 12 cycles.
Its heap-usage counters measure driver allocations, not game RSS/PSS.

The final binary returns 2,097,152 bytes in the release-reset step; v0.4.3
returns zero. Both drivers remain bounded over the 12 texture cycles. The
post-cycle allocation floor/peak is 2,502,656 bytes for the candidate and
4,599,808 bytes for v0.4.3. This supports resource reclamation in this control,
not a claim that the supplied reports demonstrated a growing staging leak.

## Allocation and budget policy

The former 8 GiB allocation guard is now bounded by physical memory minus the
existing reserve: 1 GiB for the class at or below 9 GiB physical, 512 MiB above.
The previous 8 GiB global GTT ceiling remains a separate upper bound. Requests
at least 2 MiB receive the guard. A refusal returns an allocation error; it
does not create extra RAM or make an oversized game working set fit.

Budget reporting and allocation/cache policy share a mutex-protected snapshot
of `/proc/meminfo`, cached for 250 ms. A valid zero available value differs from
an unavailable counter. Heap sizes remain stable; the shared-pool budget still
avoids granting the same available RAM independently to multiple heaps.

The BO pool supports bounded trimming with callbacks outside its lock and
prevents unsigned-capacity underflow during concurrent trimming. Evicted
objects cannot reenter the cache through their destruction callback. An
allocation failure can reclaim cached entries and retry once. No active setter
of the command-BO cacheable flag was found in the current tree, so this policy
is not presented as an observed 56 MiB game-memory saving.

Exact BCn textures still keep original compressed data and the decoded plane
needed for sampling. For example, a base-level 4096x4096 BC7 payload is 16 MiB,
while its RGBA8 decoded payload is 64 MiB before alignment and other resources.
This representation can consume substantial memory without being a leak.
The controller does not create the separate per-upload staging VkImage
described in the supplied note. Optional lossy carrier encoders remain off.

BC1 is a different path: it retains native compressed storage and is excluded
from the Quasar BC4–BC7 decode mapping. A 4096x4096 BC1 base level carries
8 MiB before alignment and mipmaps. If the defective game texture is BC1,
the new RGTC decoder cannot repair that defect; upload/copy synchronization,
view interpretation and any outer translation layer still require inspection.
The earlier extracted ATOS resources from RE2 clothing, hair and plants are
BC1 UNORM and store material data in RGB. Their alpha is 255 in the inspected
samples. The resource bound by the defective game draw has not been captured;
these asset formats are known, but the causal draw association is not.
The [current BC1 review](bc1-material-review-20261016.md) repeats comparisons
with Samsung using those private payloads and a wider native sampling matrix.
Native BC1 correctness or compact BC1 storage does not establish that the
whole game fits in RAM.

## Throughput changes

BC4/BC5 decoding assigns four invocations to a block, with four pixels per
invocation, improving parallelism and adjacent output writes. The equivalent
BPTC mapping was rejected after its BC7 timing regressed. BC6H/BC7 retain their
preceding block mapping. A constant-field BC7 mode-6 shortcut and a fragment
SSBO-loop wave32 preference were also rejected. The first complete paired
cohort measured a 14.8% higher BC7 median than v0.4.3 and higher medians in
several OIT cases. An additional seven-trial wave32/wave64 diagnostic did not
establish a reliable overall win. Correct pixels alone were insufficient to
promote these changes. The delivered decoder and subgroup policy therefore
retain the v0.4.3 implementations. Rejected binary and raw diagnostic records
stay local, separate from release evidence.

The new performance runner creates fresh paired measurements for v0.3.1,
v0.4.3 and the candidate, rotates execution order, checks rendered output and
records GPU clocks before/after each process. Cases retain their complete
identity, including OIT layer/sort settings and linear image layout. Automatic
DVFS and clock changes remain uncontrolled; native timings do not establish
game FPS or frame pacing.

## Assessment of the supplied RAM notes

The notes propose CMA exhaustion, a Wrapper staging-image leak and a Samsung
swapchain workaround using `vkDeviceWaitIdle`. The pasted process snapshots do
not contain an active Wine/RE2 process, the failing allocation, a kill reason
or a synchronized CMA trace. They do not prove that causal chain for Quasar.

Android's low-memory daemon considers memory pressure, stalls and reclaim
behavior; a universal RAM percentage cutoff is not supported by the
[Android LMKD documentation](https://source.android.com/docs/core/perf/lmkd).
The [kernel CMA interface](https://docs.kernel.org/admin-guide/mm/cma_debugfs.html)
describes contiguous pools, not a universal low-memory-kill threshold.
The read-only idle capture on this 12 GB device observed low CMA free space
alongside several GiB of MemAvailable. It is not a reproduction of the friend's
8 GB crash and is not used as a reason to reject all GPU allocations.

The inspected [vkd3d-proton swapchain source](https://github.com/HansKristian-Work/vkd3d-proton/blob/master/libs/vkd3d/swapchain.c)
drains maintenance fences or waits on its queue before destruction. The
proposed XVKD3D fork/configuration was not validated in the installed runtime.
A global device-idle patch is not included. Waiting alone does not establish
that live application resources or allocations in other contexts are freed.

For the affected phone, collect memory, PSI, GPU accounting and the actual
process exit reason across launch and failure with
[`capture-memory-pressure.py`](../../quasar/scripts/capture-memory-pressure.py).
It performs read-only capture and does not launch or modify apps. Its raw
device/app context stays local. Stock-Samsung/Wrapper-specific observations
must be distinguished from the Quasar path actually loaded by the game.

## Build and validation

The [source profile](../../quasar/radv-integration/vendored-mesa-memory-throughput-20261016/README.md)
pins 13,012 inputs on Mesa `3c51dc0c`, with cache ABI
`quasar-mesa-memory-throughput-abi-v12`. A serial Android NDK build in a fresh
directory produced the candidate. The final source manifest and stripped
artifact must match the published device evidence.

Host checks cover 160,000 concurrent pool cycles, 20,000 concurrent trims,
reentrant eviction callbacks, 31 physical-memory classes and malformed/zero
counter input. Fresh decoder checks cover 300,000 BPTC blocks, every supported
BC7/BC6 mode and 131,072 RGTC endpoint pairs against the independent Mesa CPU
reference. Unchanged carrier-encoder and Android queue-policy evidence is
retained with its input identities.

The final library is `e687d97cc03607523d3764da84ff54c2ed9117c851a608f774d3ff285c85fbe8`
(17,829,528 bytes stripped). It is the direct output of the fresh serial build.
The source-profile SHA-256 is
`6039217944d8b8fb23047480fc50508b5077a3be03b336da1d1660da24ac4a03`.

- 1,116 seeded executions pass: 558 fixtures on each of v0.4.3 and v0.4.4.
- 151 standard controls pass: 120 BCn, 18 Wrapper copies and 13 general probes.
- 40 independent CPU-reference material pairs pass with unchanged tolerance 1.
- 145 broader cases retain 82 PASS, 53 EXECUTED, five QUERY_ONLY and five SKIP
  classifications. All 52 executed raster scene readbacks match v0.4.3.
- 25 requested alias-configuration pairs match; actual alias activation remains
  uninstrumented. Optional lossy-carrier quality failures are retained, not
  converted into exact passes.
- The additional BC1 review passes 116 Samsung/native pairs, 14 private-asset
  groups with native and Wrapper comparisons, and 32 same-command-buffer
  streaming cases across the two Quasar versions. See the
  [BC1 report](bc1-material-review-20261016.md) for scope and setup exclusions.
- GPU fault counters remain unchanged. Thermal pauses use battery 42 C only.

[Public evidence](../../data/devices/SM-S926B/2026-10-16-memory-throughput/README.md)
retains artifact hashes, raw-record hashes and explicit negative results.
RE2 on 8 GB, full CTS, physical display scanout and ray-tracing execution remain
outside this validation. The existing game material defects remain open.

## Final paired performance

Five trials, three drivers and 105 fresh processes cover 19 distinct case
identities. The following values are median GPU milliseconds. A positive
reduction means less GPU time, not the same percentage increase in game FPS.
Clocks remain automatic. The separate three-pair upload series is preserved
in the evidence and is not pooled with this cohort.

| Native case | v0.3.1 ms | v0.4.3 ms | v0.4.4 ms | Time reduction vs 0.3.1 | vs 0.4.3 |
| --- | ---: | ---: | ---: | ---: | ---: |
| N-body, 36,864 bodies, batch 8 | 9.151289 | 6.647583 | 6.649126 | +27.3% | -0.0% |
| OIT 256x256, 16 layers, sorted | 2.909492 | 2.719219 | 3.162969 | -8.7% | -16.3% |
| OIT 256x256, 4 layers, unsorted | 0.383633 | 0.331523 | 0.389297 | -1.5% | -17.4% |
| OIT 256x256, 4 layers, sorted | 0.338906 | 0.364492 | 0.339961 | -0.3% | +6.7% |
| OIT 512x512, 16 layers, sorted | 10.727227 | 10.813750 | 10.831875 | -1.0% | -0.2% |
| Render 128x128, 256 passes x 1 draws, optimal | 5.496680 | 5.364375 | 5.446406 | +0.9% | -1.5% |
| Render 128x128, 256 passes x 1 draws, linear | 7.911523 | 8.048008 | 7.897812 | +0.2% | +1.9% |
| Render 3840x2160, 2 passes x 2 draws, optimal | 4.240742 | 4.251914 | 4.236445 | +0.1% | +0.4% |
| Render 3840x2160, 2 passes x 2 draws, linear | 19.795664 | 18.425977 | 14.420352 | +27.2% | +21.7% |
| Render 1920x1080, 4 passes x 4 draws, optimal | 4.384688 | 4.351602 | 4.356055 | +0.7% | -0.1% |
| Render 1920x1080, 4 passes x 4 draws, linear | 8.738008 | 9.466211 | 8.894492 | -1.8% | +6.0% |
| Render 512x512, 32 passes x 8 draws, optimal | 10.921563 | 10.700586 | 10.926016 | -0.0% | -2.1% |
| Render 512x512, 32 passes x 8 draws, linear | 16.353633 | 15.249688 | 15.183672 | +7.2% | +0.4% |
| HDR 1920x1080, VkFormat 109 | 7.077930 | 7.068516 | 7.057773 | +0.3% | +0.2% |
| HDR 3840x2160, VkFormat 109 | 21.563633 | 21.386172 | 21.602734 | -0.2% | -1.0% |
| HDR 512x512, VkFormat 97 | 0.943984 | 0.943711 | 0.945937 | -0.2% | -0.2% |
| BC4 upload, 512x512 | 0.122613 | 0.101753 | 0.083244 | +32.1% | +18.2% |
| BC5 upload, 512x512 | 0.232385 | 0.214761 | 0.134356 | +42.2% | +37.4% |
| BC7 upload, 512x512 | 1.195789 | 0.462376 | 0.450679 | +62.3% | +2.5% |

BC4/BC5 upload medians decrease by 18.2%/37.4% against v0.4.3 in this cohort.
Most of the BC7 and N-body gain over v0.3.1 was already present in v0.4.3;
those figures are not attributed to the new memory policy. BC7 retains the
preceding implementation after the experimental shortcut was rejected.

The two 256x256 OIT cases with four unsorted layers and 16 sorted layers
have 17.4% and 16.3% higher medians than v0.4.3. Other cases also move in both
directions. These remain explicit performance observations; their cause is
not established by the uncontrolled clocks or by identical shader sources.
The build is not declared universally faster or free of performance regressions.
A separate identical-binary repeatability control is retained alongside this
cohort. Whole-game frame time, shader-compile latency and memory working sets
require measurements through the normal game path.

The additional 20-process repeatability control uses two separately named
copies of each identical library, five trials per copy and the four OIT cases.
The v0.4.3 copies alone differ by 32.6% in their median for the 256x256 sorted
16-layer case; the v0.4.4 copies differ by 12.3% for the small unsorted case.
This demonstrates substantial measurement variation without changing library
bytes. It does not establish parity: the small unsorted case still warrants
investigation, and the original 105-process cohort remains the primary table.


## Package and delivery

`Quasar-v0.4.4-memory-throughput.zip` (4,334,365 bytes) was copied to the phone's
Download directory and verified there. ZIP SHA-256:
`86fe75b10da89dd18fda215109e508d9fdd48222fe66b53e34fb7b64412be966`.
The launcher driver selection, app settings and system driver were preserved.
The separate local source/evidence archive records the pinned runtime inputs,
validation derivatives and reproduction tools.
