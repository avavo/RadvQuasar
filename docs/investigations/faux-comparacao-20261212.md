# FauxVkTest: Quasar Xclipse 940 profile comparison

On 12 December 2026, native FauxVkTest 1.37 checks ran on the device under the
application UID through AdrenoTools, using the same installed executable. The
v0.4.9l RADV library was checked with `QUASAR_RAM=0` and `QUASAR_RAM=1`.
These isolated invocations are not the complete UI-triggered test.

| Check | RAM=0 | RAM=1 |
| --- | --- | --- |
| `claim.texture_compression_bc` | PASS | PASS |
| `bc.bc1_decode` / `bc.bc3_decode` | PASS | PASS |
| `perf.bc_texture_stats`, 240 s external timeout | PASS | PASS |
| `compat.nested_map` | PASS | PASS |
| `wsi.present_wait` | PASS | PASS |

The 240-second timeout applies only to the isolated performance check; it does
not prove the full app report will not stop it earlier. Cold-start compilation
can be slow, so a timeout is not by itself evidence of a driver hang.

## Fixes measured on Quasar RADV

An earlier v0.4.8 report showed `SIGSEGV` in `compat.nested_map`. The v0.4.9j
tombstone shows a write fault at an address returned by two mappings after one
mapping had been released. The Quasar driver now keeps the Xclipse 940 mapping
alive until the final unmap. Isolated checks passed on the updated driver, and
GPU readback verified both values. Nested mapping is application compatibility;
it is not a Vulkan API requirement for conforming applications.

The `wsi.present_wait` fix locates the already loaded Android Vulkan loader,
preferring the AdrenoTools memfd copy, without opening a second loader. The
isolated check passed under the application UID. An earlier root-run check
passed without the fix, so the comparison uses the application UID.

With the v0.4.9l ThinLTO library extracted from its package,
`compat.nested_map`, `wsi.present_wait`, `claim.texture_compression_bc`,
`bc.bc1_decode`, `bc.bc3_decode` and `perf.bc_texture_stats` passed in both RAM
modes. The test does not establish total memory use, game image quality or
general game stability.

## Extension availability

The v0.4.9k RADV library with `QUASAR_RAM=1` advertised
`VK_EXT_shader_module_identifier`, `VK_KHR_acceleration_structure`,
`VK_KHR_ray_query`, `VK_KHR_ray_tracing_maintenance1`,
`VK_KHR_ray_tracing_pipeline` and `VK_KHR_ray_tracing_position_fetch`.
Advertising these capabilities does not validate their forwarding or runtime
behavior in every application.

`VK_EXT_shader_early_and_late_fragment_tests`,
`VK_EXT_vertex_address_binding_unrestricted` and `VK_KHR_maintenance12` also
appeared in both v0.4.9k and the checked v0.4.9a library.
`VK_NV_raw_access_chains` appeared in none of those builds. The v0.4.9a build
advertised `VK_KHR_cooperative_matrix` and
`VK_EXT_cooperative_matrix_maintenance1`; v0.4.9k did not advertise them by
default.

## RDR2 session and current limit

The user reported that RDR2 entered after a later launch, but the same shader
remained blocked during the recorded investigation. This does not establish
that the earlier watchdog reset is fixed.

The profile results and logs remain tied to the exact tested libraries. These
checks do not reproduce or resolve the RDR2 reset. See the
[RDR2 reset review](rdr2-reinicio-jim-20261212.md).
