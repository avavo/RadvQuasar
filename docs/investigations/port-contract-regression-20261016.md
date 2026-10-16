# Platform integration reimplementation

The successor to v0.4.2 replaces the remaining substantial integration routines
reviewed in the previous source audit with local Quasar implementations. The
driver still builds on Mesa RADV, the Samsung kernel interface, and historical
porting knowledge. This work does not establish clean-room origin or exclusive
authorship of the complete driver.

## Implementation

| Area | Local implementation and resulting behavior |
| --- | --- |
| BCn views and memory sharing | `quasar_bc_layout.h` composes application swizzles with carrier channels, validates explicit supported source/carrier pairs, and compares typed surface and mip layouts without comparing structure padding. |
| Buffer uploads | `quasar_meta_bc.c` owns each BCn upload region, including raw-copy or direct-buffer input, decode dispatch, producer ordering and deferred output visibility. Ordinary ASTC/ETC copies retain the upstream Mesa flow. RGB and PVRTC repairs remain active. |
| Queue and draw setup | `quasar_radv_platform.c` builds a queue policy, counts the actual context entries, restores the existing kernel/capture-derived context table, and handles CVC, cache, power, NGG and stage overrides. Out-of-range context offsets are rejected. |
| Device and shader encoding | `quasar_device_contract.h` resolves the supported device identity, memory placement and instruction encoding. `quasar_gpu_policy.h` packs mip/LOD fields using the selected descriptor layout. Command and instruction generations remain distinct. |
| Buffer memory | The entire address32 allocation must fit its 4 GiB window. A mismatched allocation is released and returns an allocation/capture-address error. System-memory placement, import residency and auxiliary heap reporting use Quasar contracts. |
| Android | Linear layout inference validates allocation bounds and native-handle counts. Fence import uses an explicit wait/import interface that preserves best-effort prewaiting, special negative descriptors and import error propagation. |
| Command-buffer lifetime | Push-set objects, transient lists and acceleration-structure tracking are initialized once before fallible stream creation. Duplicate pointer-set initialization and its leaked first allocation are removed; allocation failures receive safe cleanup. |

The alias policy permits only the BC3/EAC carrier pairs implemented by the local
buffer-input encoders. It does not certify ASTC carrier experiments. Exact
decoded storage remains the default; lossy compressed encoders remain optional.
No encoder-quality improvement is claimed by this integration rewrite.

The Vulkan entrypoints and packet/register values remain constrained by their
interfaces. For example, the DRM modifier creation layout must provide a zero
`size`; allocation bounds are checked separately. This follows
[Khronos VUID size-02267](https://docs.vulkan.org/refpages/latest/refpages/source/VkImageDrmFormatModifierExplicitCreateInfoEXT.html).
The separation between command submission, register programming and kernel
memory management follows the responsibilities described in the
[Mesa RADV documentation](https://docs.mesa3d.org/drivers/radv.html).

## Source identity and provenance

The source profile is
[`vendored-mesa-port-contract-20261016`](../../quasar/radv-integration/vendored-mesa-port-contract-20261016/README.md):
Mesa `3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf`, 13,011 pinned inputs and cache
ABI `quasar-mesa-port-contract-abi-v11`. The four retired BCn source files remain
required absences. Manifest creation now carries these required absences from
the preceding profile instead of silently dropping their checks.

The same context comparison used for v0.4.2 finds 190 matching lines in 42 files,
previously 373 in 44. Every remaining fragment was read. Their reviewed forms
are 33 upstream Android-header lines, 89 include/build/documentation lines,
43 ABI/capability/hardware bindings and 25 common control-flow or local-helper
integration lines. These categories describe the fragments' current form and
use; they are not exclusive-authorship determinations.

Coincident executable bindings remain, including descriptor-generation
propagation, resource-level conditions, compute-program and GS-output register
assignments, capability declarations and generic BO helper returns. Changing
these names or hardware numbers solely to reduce a matching count would not
create a new implementation. Required notices and historical evidence remain.
The comparison does not inspect every possible implicit historical influence;
the behavioral module review is recorded separately from textual matching.

## Validation

Host policy checks pass for 2,401 component mappings, 120 address ranges,
44 layout mutations, 131,072 descriptor mip/LOD combinations against the AMD
register macros, 496 memory-capacity configurations and 13,398 Android-layout
checks. The sync suite covers export fallback and 72 import permutations.
The Android unit runner passes 96 queue-policy configurations, ordered and
bounded context writes, eight CVC entries, power guards and override bounds.

Device regression against the published v0.4.2 library is complete:

- 558 seeded BCn cases per driver, 1,116 executions: all pass the unchanged
  CPU oracle thresholds with intact readback guards.
- 151 standard native controls: 120 BCn, 18 Wrapper image copies and 13 general
  rendering/compute controls, all pass.
- 145 broader cases: 82 PASS, 53 EXECUTED, five QUERY_ONLY and five SKIP.
  All 52 executed raster scene readbacks are byte-identical to v0.4.2.
- 40 CPU-reference material pairs pass. All four PVRTC fixture groups and
  RGB/host-copy controls pass.
- 25 requested alias-configuration pairs render identically. Actual surface
  alias activation is not independently instrumented.

GPU fault counters stay unchanged, and no concurrent Faux benchmark is recorded.
The candidate library SHA-256 is
`b8bc4f9a406f7841ee5ba720371ad563c85babc71eb9af9ed4c7ae962a1ca9f9`.
It is the stripped output of the fresh build. A second independent rebuild is
not claimed. The first parallel host build exhausted available memory; the
subsequent serial build completed. This host-resource failure is separate from
device validation. The battery pause threshold remains 42 C.

[Published results and identities](../../data/devices/SM-S926B/2026-10-16-port-contract/README.md)
retain hashes of the private originals. Decoder and encoder host evidence from
the preceding release is retained only where the tested algorithm inputs are
unchanged; the platform host and Android unit checks above were run anew.

## Timings and optional quality

Fresh three-pair upload medians were:

| Format | v0.4.2 ms/upload | v0.4.3 ms/upload |
| --- | ---: | ---: |
| BC4 | 0.108144 | 0.081754 |
| BC5 | 0.229440 | 0.230071 |
| BC7 | 0.530264 | 0.541340 |

Automatic clock scaling and sample variation prevent a general FPS conclusion.
BC5 and BC7 are close in this sample; their candidate median times are about
0.3% and 2.1% higher. The lower BC4 median is not presented as a game gain.

Optional compressed-carrier maximum component errors remain unchanged from
v0.4.2: BC4/BC3 2, BC5/EAC 11, signed BC4/BC5 EAC 14, BC7/BC3 215 and BC7 sRGB
248. These diagnostics still fail the exact CPU thresholds and are recorded as
lossy quality results, not successful exact decoding. The modes remain off by
default.

Normal resource lifetime is exercised by the native controls; injected host
allocation failures are not certified. Full CTS, games, physical display
scanout, RT execution and other Xclipse models remain outside this validation.
