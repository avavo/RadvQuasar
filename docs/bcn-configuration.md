# BCn configuration on Quasar v0.4.9M and later

The v0.4.9M package includes BCnShim 1.0.12 as its default layer. These
environment variables are read when the Vulkan process starts; close and
reopen the game after changing them.

## Driver selection

| Environment | Selected path | Additional behavior |
| --- | --- | --- |
| No Quasar selector set | BCnShim 1.0.12 | Package default. |
| `QUASAR_BCN=1` | Quasar RADV | Uses the standard Quasar BCn policy; the recorded v0.4.9M probe reports an 8 GiB heap. |
| `QUASAR_RAM=1` | Quasar RADV | Enables the legacy RAM preset: BCn mode 2, BC5 aliasing, unsigned BC6H RGB9E5, and a 2 GiB reported heap by default. |
| Any `QUASAR_BCN_FIDELITY`, `QUASAR_BCN_LOW_MEMORY` or `QUASAR_BCN_EXTREME_MEMORY` set to `1` | Quasar RADV | Selects the corresponding BC7 carrier even if the Shim would otherwise be the default. |

If both `QUASAR_BCN=1` and `QUASAR_RAM=1` are set, the RAM preset also
applies. `RADV_XCLIPSE_HEAP_MB=0` removes the reported heap cap; it does not
reserve physical memory or guarantee that Android will keep the game alive.

## BC7 memory and fidelity profiles

Set at most one profile. If multiple variables are `1`, Fidelity wins; otherwise
Extreme Memory wins over Low Memory. Values other than `1` are treated as off.

| Variable | BC7 carrier | Approximate BC7 storage relative to 4×4 | Notes |
| --- | --- | --- | --- |
| `QUASAR_BCN_FIDELITY=1` | Default 4×4 Quasar carrier | 1× | The compatibility/default choice. It does not promise bit-identical output to the BC7 reference format. |
| `QUASAR_BCN_LOW_MEMORY=1` | ASTC 8×8 | ¼ | Lossy transcode; available for eligible 2D and 3D images. |
| `QUASAR_BCN_EXTREME_MEMORY=1` | ASTC 12×12 | About 1/9 | Lossy transcode for eligible 2D images. BC7 3D images use ASTC 8×8; 1D images retain the default carrier. |

The ratios describe BC7 backing storage only. They are not total game-memory
reductions. External, sparse, host-transfer, storage and block-view images may
use fallback paths, so the actual saving depends on the game workload.

`QUASAR_RAM=1` no longer forces BC7 through lossy ASTC 12×12 by default.
This default was changed after reports of visibly corrupted colors. Selecting
`QUASAR_BCN_EXTREME_MEMORY=1` explicitly opts back into ASTC 12×12. The source
policy and host checks are recorded in the
[v0.4.9M build report](../quasar/radv-integration/vendored-mesa-v049m/build-validation.json);
the RDR2 visual fix has not been confirmed in a post-change game run. See the
[RDR2 review](investigations/rdr2-reinicio-jim-20261212.md).

## Other BCn behavior

- BC1/BC2/BC3 keep the existing policy. BC4/BC5 use the selected BCn mode and
  their Xclipse carrier options; BC5 ASTC can be disabled with
  `QUASAR_BC5_ASTC=0`.
- `QUASAR_BCN_COMPRESSED=0` disables compressed carriers in the Quasar
  selector. It does not switch back to BCnShim; select the layer separately.
- BC6H unsigned RGB9E5 is part of the RAM preset. Disable it with
  `QUASAR_BC6H_RGB9E5=0`. Signed BC6H remains on the existing fallback.
- The older `QUASAR_BC7_ASTC_ONLY`, `QUASAR_BC7_ASTC_BLOCK`,
  `QUASAR_BC7_ASTC_8X8`, `QUASAR_BC7_BC3` and alias overrides remain available
  for focused experiments. Avoid mixing them with the three named profiles
  when comparing results.

## DXVK, VKD3D and RDR2

On the exact v0.4.9M library, capability probes passed the recorded minimum
DXVK 3.2.1 and VKD3D-Proton 3.2 gates with both `QUASAR_BCN=1` and
`QUASAR_RAM=1`. The default BCnShim path failed those gates because its Vulkan
wrapper exposes lower limits and fewer required extensions. These checks did
not run DXVK, VKD3D, CTS, a game or the presentation path. See the
[device results](../data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md).

The BCnShim is a packaged third-party binary; its source is not included in the
provided archive. Do not assume that a feature hidden by the Shim is supported
by its wrapper. For the recorded DXVK/VKD3D capability profile, use
`QUASAR_BCN=1` or `QUASAR_RAM=1` before launching the game.

The GPU maximum clock, CPU minimum clock and wakeup-latency controls are
Samsung/kernel or scheduler features, not Vulkan ICD options. This package
does not change thermal controls or implement those system-level settings.
The AdrenoTools archive contains only `meta.json` and `vulkan.quasar.so`.
