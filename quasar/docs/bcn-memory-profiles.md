# BCn and memory profiles

Quasar RADV uses its own BCn policy by default. These environment variables
are read when the process initializes Vulkan.

| Variable | Default | Effect |
| --- | --- | --- |
| `QUASAR_BCN=1` | Unset | Compatibility alias for the standard Quasar BCn policy; that policy is already the default. |
| `QUASAR_RAM=1` | `0` | Enables the existing RAM profile. It changes the BC4/BC5 memory carriers and the reported heap preset. |
| `QUASAR_ASTC_12=1` | `0` | Selects ASTC 12×12 for eligible BC7 2D images. Eligible BC7 3D images fall back to ASTC 8×8; 1D images retain the standard carrier. |

`QUASAR_RAM=1` does not enable ASTC 12×12. Set `QUASAR_ASTC_12=1` separately
to opt into that lossy BC7 carrier. Its roughly one-ninth backing-storage
ratio applies only to eligible BC7 images; it does not predict total game
memory use. Native Xclipse 940 ASTC support is required.

`QUASAR_BCN_COMPRESSED=0` remains available as an advanced override to disable
Quasar's compressed carriers. The existing mode `1` and mode `2` storage
policies remain unchanged.

Maximum GPU clock, minimum CPU clock and scheduler wakeup priority are
Samsung/kernel controls. They are not implemented by these driver variables
and are not changed by the Quasar package.
