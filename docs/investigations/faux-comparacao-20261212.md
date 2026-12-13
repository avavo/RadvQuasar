# FauxVkTest: Xclipse 940 profile comparison

On 12 December 2026, native FauxVkTest 1.37 checks ran on the device under the
application UID through AdrenoTools, using the same installed executable. The
tested libraries were the original v0.4.9a with `QUASAR_RAM=1`, v0.4.9k with
`QUASAR_RAM=0` (BCnShim), and v0.4.9k with `QUASAR_RAM=1` (compressed Quasar
driver). These isolated invocations are not the complete UI-triggered test.

| Check | v0.4.9a RAM=1 | v0.4.9k RAM=0 | v0.4.9k RAM=1 |
| --- | --- | --- | --- |
| `claim.texture_compression_bc` | PASS | PASS | PASS |
| `bc.bc1_decode` / `bc.bc3_decode` | PASS | PASS | PASS |
| `perf.bc_texture_stats`, 240 s external timeout | PASS | PASS | PASS |
| `compat.nested_map` | SIGSEGV | SIGSEGV | SIGSEGV |
| `wsi.present_wait` | PASS | FAIL, returns -7 | PASS |

The v0.4.9j full report classified `perf.bc_texture_stats` as `hung` even
though its BC checks passed. That process log shows BCnShim active, no pipeline
cache or kernel directory, and a 9.27-second compilation still in progress.
In an isolated RAM=0 rerun, two compilations took 9.27 and 23.90 seconds; the
thread waited 32.65 seconds before returning. Cold-start shader compilation is
a strong timeout hypothesis, not proof that every hang has this cause. No
global BCnShim configuration was changed.

## Fixes measured on the updated driver

The v0.4.8 full report also showed SIGSEGV in `compat.nested_map`, while the
Samsung driver passed. The v0.4.9j tombstone shows a write fault at the address
returned by two mappings after one mapping had been released. The updated
Quasar driver keeps the Xclipse 940 mapping alive until the final unmap.
Isolated Faux checks passed on the development driver with and without
BCnShim, and the GPU readback verified both values. Nested mapping is treated
as application compatibility; it is not a Vulkan API requirement for
conforming applications.

For `wsi.present_wait`, the Shim call prevented detection of Android's already
loaded Vulkan loader, so the driver returned `VK_ERROR_EXTENSION_NOT_PRESENT`.
The fix locates the loaded Android loader, preferring the AdrenoTools memfd
copy, without opening a second loader. The isolated check passed with RAM=0 on
the experimental fix. An earlier root-run check passed even without the fix,
so the comparison uses the application UID.

With the v0.4.9l ThinLTO library extracted from the final ZIP,
`compat.nested_map`, `wsi.present_wait`, `claim.texture_compression_bc`,
`bc.bc1_decode`, `bc.bc3_decode` and `perf.bc_texture_stats` all passed in both
RAM=0 and RAM=1, under the application UID. The isolated performance check had
a 240-second external timeout; it does not prove that the full app report will
not stop it earlier.

## Extension availability

On-device extension enumeration showed that v0.4.9k with BCnShim/RAM=0 did not
advertise `VK_EXT_shader_module_identifier`, `VK_KHR_acceleration_structure`,
`VK_KHR_ray_query`, `VK_KHR_ray_tracing_maintenance1`,
`VK_KHR_ray_tracing_pipeline` or `VK_KHR_ray_tracing_position_fetch`. The same
library with RAM=1 advertised all six. The Shim is a third-party binary whose
source was not provided; it is unsafe to advertise features that the wrapper
filters without validating forwarding and behavior.

`VK_EXT_shader_early_and_late_fragment_tests`,
`VK_EXT_vertex_address_binding_unrestricted` and `VK_KHR_maintenance12` appear
in both v0.4.9k profiles and in the checked v0.4.9a binary.
`VK_NV_raw_access_chains` appears in none of those three. The v0.4.9a binary
advertises `VK_KHR_cooperative_matrix` and
`VK_EXT_cooperative_matrix_maintenance1`; v0.4.9k does not advertise them by
default in either profile.

## RDR2 session and current limit

During a later RDR2 launch with the v0.4.9l BCnShim, `sc_guard` reported an old
shader list and repeatedly rejected a graphics pipeline with error -13.
`app.rdr2.exe.sc_hoist=0` was added only to the private Winlator auto-config
file, after preserving the previous file. The global BCnShim configuration
was not changed. On the next run, the log stopped attributing rejection to
`sc_hoist`, but the same shader remained blocked. The block list was preserved.
The user said the game entered despite the warning; this does not establish
that the earlier watchdog reset is fixed.

The profile results, logs and extension lists were retained locally because
they may contain device and application details. These checks do not reproduce
or resolve the RDR2 reset. See the [RDR2 reset review](rdr2-reinicio-jim-20261212.md).
