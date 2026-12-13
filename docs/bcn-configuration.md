# BCn and memory configuration

Quasar RADV is loaded directly and is the package default. `QUASAR_BCN=1` is
the compatibility switch for the driver's standard BCn policy; no separate
driver selector is required.

| Variable | Default | Effect |
| --- | --- | --- |
| `QUASAR_BCN=1` | Standard driver policy | Keeps the regular Quasar BCn behavior. This is also the behavior when the variable is unset. |
| `QUASAR_RAM=1` | `0` | Enables the existing lower-memory profile, including its BC4/BC5 carriers and reported heap preset. |
| `QUASAR_ASTC_12=1` | `0` | Explicitly uses ASTC 12×12 as the BC7 carrier for eligible 2D images. Eligible 3D images use ASTC 8×8; 1D images keep the standard carrier. |

ASTC 12×12 is lossy and requires native Xclipse 940 ASTC support. Its roughly
one-ninth BC7 backing-storage ratio applies only to eligible BC7 images, not to
total game memory. `QUASAR_RAM=1` does not turn ASTC 12×12 on by itself.

`QUASAR_BCN_COMPRESSED=0` remains an advanced override for disabling Quasar's
compressed carriers; modes `1` and `2` retain the driver's BC storage policies.
These overrides are separate from the BC7 ASTC option.
