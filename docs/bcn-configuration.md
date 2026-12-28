# BCn and memory configuration

Quasar RADV is loaded directly and is the package default. `QUASAR_BCN=1` is
the compatibility switch for the driver's standard BCn policy; no separate
driver selector is required.

| Variable | Default | Effect |
| --- | --- | --- |
| `QUASAR_BCN=1` | Standard driver policy | Keeps the regular Quasar BCn behavior. This is also the behavior when the variable is unset. |
| `QUASAR_RAM=1` | `0` | Enables the existing lower-memory profile, including its BC4/BC5 carriers and reported heap preset. |
| `QUASAR_MEMORY_LIMITS=0` | `1` on Xclipse 940 | Disables live Android headroom reporting through `VK_EXT_memory_budget` and the existing large-BO admission guard, then restores RADV's estimate. New BO requests of at least 2 MiB can be rejected beyond the total-memory-derived cap (maximum 8 GiB) or the 8 GiB GTT ceiling. It does not reclaim existing BOs. |
| `QUASAR_940_BCN_EXACT=1` | `0` on Xclipse 940 | Uses decoded carriers for exact BC4-BC7 texels. This can use substantially more memory for BC7 images. |
| `QUASAR_ASTC_12=1` | `0` | Explicitly uses ASTC 12×12 as the BC7 carrier for eligible 2D images. Eligible 3D images use ASTC 8×8; 1D images keep the standard carrier. |

ASTC 12×12 is lossy and requires native Xclipse 940 ASTC support. Its roughly
one-ninth BC7 backing-storage ratio applies only to eligible BC7 images, not to
total game memory. `QUASAR_RAM=1` does not turn ASTC 12×12 on by itself.

`QUASAR_BCN_COMPRESSED=0` remains an advanced override for disabling Quasar's
compressed carriers; modes `1` and `2` retain the driver's BC storage policies.
These overrides are separate from the BC7 ASTC option.

On Xclipse 940, BC7 uses the compact BC3 carrier by default. The original BC7
and BC3 surfaces can share storage when their layouts match. Set
`QUASAR_940_BCN_EXACT=1` to use decoded RGBA8 instead. That exact path retains
the source blocks for raw copies and can require roughly five times the BC7
backing storage before tiling and mip overhead. The BC3 carrier is lossy, so
this default favors memory use over exact decoded texels. PGO does not change
this format policy.
