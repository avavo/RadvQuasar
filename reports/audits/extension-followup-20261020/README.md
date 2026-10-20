# Extension follow-up — 2026-10-20

The requested extensions were not added to the production advertisement.
The marker extension already present was exercised; interlock remains
unvalidated, and pageable device-local memory remains unimplemented.
No games, game logs, logcat, bugreports or crash dumps were collected.

## Interlock

The v1 probe omitted enabling `fragmentStoresAndAtomics` and `shaderInt64`.
Its results alone do not establish a valid Vulkan interlock contract failure.
The new v2 probe explicitly checks and enables both features, in addition to
buffer device address and pixel interlock. The corrected source was compiled
under the original file name during this experiment; those exact source bytes
are preserved as `quasar/tools/vk-interlock-contract-v2-probe.c`. The historical
v1 file is unchanged so previous source manifests remain reproducible.

A different driver hypothesis was tested: retain ACO's GFX11 interlock wait
protocol, suppress the old collision-wave argument/register setup, and use
the GFX11 intrinsic-rate controls. A cache tag isolates opt-in interlock shaders.
The four production-file changes are preserved in the rejected patch, then
were restored byte-for-byte. No changes to ACO were made in this experiment.

| Library | Instanced triangles | Pixels | Count/order result |
| --- | ---: | ---: | --- |
| Existing BC7 memory candidate | 1 | 64 | PASS |
| Existing BC7 memory candidate | 64 | 4,096 | FAIL; final counts 14–20, expected 64 |
| GFX11 frontend experiment | 1 | 64 | PASS |
| GFX11 frontend experiment | 64 | 4,096 | FAIL; final counts 14–21, expected 64 |

Each overlap case failed count and order at every pixel. Buffer guards stayed
intact. These results concern ordered pixel interlock only; sample interlock
was not certified. GPU temperatures were 31–32 °C and the six sampled GPU fault
counters remained unchanged. Tests used the explicit `RADV_XCLIPSE_POPS=1`
override and disabled shader caching. The shipping/default gate remains off.

## Buffer markers

`VK_EXT_progress_marker` is absent from the local registry and from the public
[Khronos registry](https://raw.githubusercontent.com/KhronosGroup/Vulkan-Docs/main/xml/vk.xml)
checked on this date. No private alias was invented under that name.

`VK_AMD_buffer_marker` is already advertised by the existing BC7 memory
candidate. The new native probe enabled synchronization2 and exercised
`vkCmdWriteBufferMarkerAMD` and `vkCmdWriteBufferMarker2AMD` at top-of-pipe,
bottom-of-pipe, transfer and all-commands stages. Four submissions returned
all 512 expected values at nonzero offsets; 6,144 guard-byte checks passed.
The host-read dependency and bounded fence waits were explicit. This validates
these writes and guards, not every possible ordering with other GPU work.
Temperature was 30–32 °C and fault counters did not change.

## Pageable memory

The SGPU kernel source still demonstrates process-level swap and submission
list priority. This review did not establish transparent allocation-level
paging with dynamic priorities. No setter stub, feature advertisement or
claim of completed support was added. See the existing
[contract review](../../../docs/investigations/extension-contract-review-20261020.md).

## Evidence

- `public/interlock-device.json`: exact parent/candidate/probe/SPIR-V hashes, results,
  temperatures and GPU fault counters.
- `public/marker-device.json`: exact existing driver/probe hashes and marker results.
- `public/rejected-gfx11-frontend.patch`: rejected experiment, excluded from production.
- `public/scope.json`: source hashes and explicit limits of this round.

No build or ZIP containing newly enabled extensions was delivered. This
experiment does not establish the cause or resolution of game closures.
