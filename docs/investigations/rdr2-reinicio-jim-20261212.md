# RDR2: reset evidence, regressions, and fixes

Updated 13 December 2026. This review concerns the Xclipse 940 only; other
GPU-specific paths are out of scope. The reference comparison was JimVulkan's
[RADV Xclipse commit `1fb017bd`](https://github.com/JimVulkan/radv-xclipse/commit/1fb017bd6fd0509b82f08463b89b53d05409b35f),
as recorded on 12 December. This is not a claim that all 89 changed files in
that commit have been ported or are equivalent.

## Evidence by Quasar version

| Version | RDR2 evidence | What it establishes |
| --- | --- | --- |
| v0.4.9a | The user recalls intermittent freezes with `QUASAR_RAM=1`, but not the later phone reset. | Useful history, not a controlled comparison against newer builds. |
| v0.4.9h/i | The kernel log records a 16-byte GPU write blocked by S2MPU, followed about five seconds later by a `gfx_0.0.0` timeout, failed GPU quiesce and explicit watchdog reset on i. The h capture ends during recovery. | A blocked access and failed recovery precede the recorded reset. They do not identify the BO, instruction or responsible component. |
| v0.4.9k | Winsys changes retain resident BOs and queue dependencies until an ioctl submission is accepted. Focused host-pointer and submission probes passed. RDR2 was not run on this package. | A concrete lifetime/submission defect was fixed; it is not a confirmed RDR2 fix. |
| v0.4.9l | FauxVkTest checks for nested mappings, Android `present_wait`, BC claims/decode and BC texture stats passed under both profiles. A later launch entered the game despite a BCnShim shader-guard warning. | Selected API/loader checks pass. This does not establish RDR2 stability or explain the reset. |
| v0.4.9M/N | No RDR2 game run is recorded. | Neither a reset nor a fix is confirmed on the current profiles. |

The physical S2MPU address must not be compared directly to a driver virtual
address. Nearby BO frees do not prove a use-after-free. The kernel message
`HW defect detected` is diagnostic text, not evidence of physical damage. The
available capture does not establish a thermal shutdown.

## Regression review and current correction

The user reported purple textures with the Quasar RAM profile while the other
two driver profiles looked correct. The earlier RADV RAM preset routed BC7
through a lossy ASTC 12×12 carrier by default. That path is a plausible match
for the color loss. Commit `532bb9ae5` disabled the forced BC7 ASTC-only route
by default; the v0.4.9M policy keeps that correction. ASTC 12×12 is now an
explicit opt-in through `QUASAR_BCN_EXTREME_MEMORY=1`.

The BC7 selector's host policy checks pass in the v0.4.9M build record. This
does **not** confirm that RDR2's purple textures are fixed: there is no post-
change RDR2 capture or visual comparison. Treat this as the strongest identified
texture regression and a source-level correction awaiting game confirmation.

The source diff after v0.4.9k also includes nested mapping / Android
`present_wait` compatibility changes in v0.4.9l, BCn profiles in v0.4.9M,
and asynchronous ADPF reporting in v0.4.9N. The FauxVkTest record covers
selected v0.4.9l paths; the DXVK/VKD3D capability record covers the v0.4.9M
library. Neither exercises RDR2. The v0.4.9N build has no device/game result.
The available evidence therefore shows **no proven new RDR2 gameplay regression
after v0.4.9k**, but also **no basis to declare the reset fixed**.

## Additional gaps from the Jim comparison

- `mesa/src/amd/vulkan/nir/radv_nir_xclipse_sampling.c` returns without applying
  the experimental sampling changes for sparse accesses or non-uniform texture
  and sampler descriptors. Jim's path propagates non-uniformity for some
  filters; exact coverage varies, and sparse handling has separate constraints.
  This compatibility gap has not been tied to the blocked write.
- Quasar's linear RGB96 sampling path is optional. A global barrier after a CPU
  write failed an isolated test, and external memory and cross-queue behavior
  remain unverified. No evidence shows that RDR2 enabled this path.
- MinLOD, min/max, 3D filtering, shadow and anisotropic paths have focused
  passing tests, not complete coverage of feature combinations, sparse images
  or concurrent queues. Jim's code and Quasar's adaptations are not identical.
- FP64, atomics, NGG queries, EXEC dependency protection and CP DMA prefetch
  handling have Quasar implementations, but this does not prove full parity.
  The prefetch was disabled in the reset capture; Jim's PGO profile is for a
  different binary/workload and is not evidence of a fix.

## Winsys lifetime review

The submission path had concrete issues: newly imported BOs could be removed
before kernel acceptance, dropped on an allocation failure before submission,
or omitted from all lists if growing the main list failed. A queue dependency
could also be marked consumed before the ioctl was accepted. The v0.4.9k
changes keep new BOs listed until an accepted submit, report allocation failure,
force revalidation after a failed submission, and leave dependencies pending
until the ioctl succeeds.

The Android driver build passed. On the Galaxy, a test with 128 host-pointer
allocations and 200 submits passed, as did 64 allocations with the optimization
disabled and 64 in wrapper mode. An isolated harness around the production
function used lock stubs and injected `malloc` failure to check repeated
snapshots, BO retention and retry. It did not model real concurrency or ioctl
failure, and does not prove an RDR2 fix. One queue probe was skipped because no
separate compute family was available. The 940 dma-buf import submission policy
was left unchanged because the reference records resets when such imports are
listed; changing it needs an isolated test against the kernel.

The v0.4.9k ThinLTO package's exact library passed the recorded HAL and BC1
checks with `QUASAR_RAM=1`; the internal driver also passed the host-pointer
and submit probes. Winlator, ioctl-failure behavior and RDR2 were not tested on
that package. `QUASAR_RAM=1` selected the internal Quasar driver/profile rather
than BCnShim for this comparison.

## What would close the RDR2 issue

Capture the same game scene with the exact library hash and profile identified,
correlating S2MPU/PTE mappings with submitted command buffers and BO lifetime.
`RADV_DEBUG=hang` may help but serializes execution and can change the failure;
compare it with an uninstrumented run. A control using the system driver or
BCnShim can narrow the scope, but a single negative run cannot rule out an
intermittent fault. Keep raw device addresses and private logs local.

The older [RDR2 Vulkan investigation](rdr2-vulkan/README.md) and the
[FauxVkTest/profile comparison](faux-comparacao-20261212.md) retain the
version-specific evidence. The reset's initiating write and whether the
v0.4.9k lifetime correction resolves it remain open.
