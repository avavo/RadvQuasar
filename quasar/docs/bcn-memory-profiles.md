# BCn and memory profiles

Quasar RADV uses its own BCn policy by default. These environment variables
are read when the process initializes Vulkan.

| Variable | Default | Effect |
| --- | --- | --- |
| `QUASAR_BCN=1` | Unset | Compatibility alias for the standard Quasar BCn policy; that policy is already the default. |
| `QUASAR_RAM=1` | `0` | Enables the existing RAM profile. It changes the BC4/BC5 memory carriers and the reported heap preset. |
| `QUASAR_MEMORY_LIMITS=0` | `1` on Xclipse 940 | Disables the live Android headroom estimate returned through `VK_EXT_memory_budget` and the existing large-BO admission guard. New BO requests of at least 2 MiB can be rejected beyond the total-memory-derived cap (maximum 8 GiB) or 8 GiB GTT ceiling. Existing BOs are not reclaimed. |
| `QUASAR_940_BCN_EXACT=1` | `0` on Xclipse 940 | Opts into decoded BC4-BC7 carriers. BC7 exact storage can use substantially more memory than the compact carrier. |
| `QUASAR_ASTC_12=1` | `0` | Selects ASTC 12×12 for eligible BC7 2D images. Eligible BC7 3D images fall back to ASTC 8×8; 1D images retain the standard carrier. |
| `QUASAR_BC7_BC3=1` | `0` on Xclipse 540; `1` otherwise | Opts into the smaller, lossy BC7-to-BC3 memory carrier. Xclipse 540 defaults to decoded RGBA for BC7 fidelity; set `0` explicitly for the decoded carrier on other profiles. |

On Xclipse 940, BC7 uses the compact BC3 carrier by default, matching the
v0.4.9T storage policy. When the layouts match, the original BC7 blocks and
sampled BC3 carrier share the same allocation. `QUASAR_940_BCN_EXACT=1`
selects decoded RGBA8 and keeps the original blocks separately for raw copies.
That exact path can use roughly five times the backing storage for BC7 images
before tiling and mip overhead. BC3 is lossy, so applications that prefer
exact decoded texels can opt back into the exact path.

`QUASAR_RAM=1` does not enable ASTC 12×12. Set `QUASAR_ASTC_12=1` separately
to opt into that lossy BC7 carrier. Its roughly one-ninth backing-storage
ratio applies only to eligible BC7 images; it does not predict total game
memory use. Native Xclipse 940 ASTC support is required.

On Xclipse 540, the standard mode-1 profile stores BC4 UNORM as exact R8 and
BC7 as decoded RGBA. R8 and BC3 use the same one byte per texel in this path;
the BC7 change uses more memory than BC3. `QUASAR_BC7_BC3=1` opts back into the
lossy BC7 carrier. RAM mode 2 retains its EAC BC4 carrier and its documented
small channel differences.

`QUASAR_BCN_COMPRESSED=0` remains available as an advanced override to disable
Quasar's compressed carriers. The existing mode `1` and mode `2` storage
policies remain unchanged.

The unvalidated RAM adaptive and recycling previews based on v0.4.9T are not
enabled in v0.4.9V. The earlier memory pressure and upload-release policy is
retained; command-stream IBs and CPU-upload BOs are not newly marked for
the preview's reuse pool. `QUASAR_RAM` remains a separate, opt-in texture and
heap profile as described above.

Maximum GPU clock, minimum CPU clock and scheduler wakeup priority are
Samsung/kernel controls. They are not implemented by these driver variables
and are not changed by the Quasar package.
