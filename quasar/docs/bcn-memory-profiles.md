# BCn memory profiles

These variables are read when the process initializes Vulkan. In the v0.4.9M
package, BCnShim remains the default when no Quasar selector is set.
`QUASAR_BCN=1` or `QUASAR_RAM=1` selects Quasar RADV. Any named profile set to
`1` also selects RADV so the profile is not intercepted by the Shim.

On RADV, `QUASAR_BCN_FIDELITY=1` selects the default BC7 4×4 carrier and takes
priority over the compact profiles. It is the compatibility choice; it does
not mean that a transcode to BC3 is bit-identical to reference BC7. BC1/BC2/BC3
keep their existing policy, while BC4/BC5 follow the `QUASAR_RAM` mode.

| Variable | Default | Effect |
| --- | --- | --- |
| `QUASAR_BCN_FIDELITY` | `0` | `1` selects the default 4×4 BC7 carrier and overrides the compact profiles. |
| `QUASAR_BCN_LOW_MEMORY` | `0` | `1` transcodes eligible BC7 2D and 3D images to ASTC 8×8, using about one quarter of the 4×4 BC7 backing storage. |
| `QUASAR_BCN_EXTREME_MEMORY` | `0` | `1` uses ASTC 12×12 for eligible 2D images, about one ninth of the 4×4 BC7 backing storage. 3D uses ASTC 8×8; 1D retains the default carrier. |

If all three variables are `0`, the selected layer's default applies: BCnShim
unless `QUASAR_BCN=1`/`QUASAR_RAM=1` selected RADV, or the RADV profile chosen
by those selector variables. Extreme Memory wins if both compact profiles are
set; Fidelity wins over either. Use `0` or `1`; other values are treated as
disabled.

The ratios apply only to BC7 backing storage compared with its 4×4 carrier.
They are not total game-memory reductions. Compact profiles are lossy. Synthetic
tests show their differences from reference decoding; image quality and total
memory use still need in-game checks. `QUASAR_RAM=1` keeps the BC4/BC5 memory
carriers but no longer forces BC7 to ASTC 12×12. That lossy mode requires the
explicit `QUASAR_BCN_EXTREME_MEMORY=1` selector.

`QUASAR_BCN_COMPRESSED=0` remains available after selecting RADV to disable
Quasar's compressed carriers. This used more memory in recorded tests. BC7
ASTC 8×8/12×12 profiles require the Xclipse 940 ASTC carrier support.

Maximum GPU clock, minimum CPU clock and scheduler wakeup priority are
Samsung/kernel controls. They are not implemented by these driver variables
and require a separate root/kernel module. The AdrenoTools package contains
only `meta.json` and `vulkan.quasar.so`.
