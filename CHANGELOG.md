# Changelog

## Quasar 0.5.9

- Record QAS-07 Round 16 closure and validation limits. The round adds documentation only.

- Integrate QAS-01 through QAS-07 and native per-device event and policy endpoints.
- Adapt native resource hooks to successful Vulkan operations and preserve
  disjoint image-plane binding and existing Xclipse memory policies.
- Package one Android ARM64 ThinLTO build with the reused 540/940 MultiPGO profile.
- Add Linux contract CI and record the limits of the RDR2 diagnosis and device validation.

## Quasar 0.5.8-rc14

- Add a single Android ARM64 MultiPGO package combining freshly trained
  Xclipse 540 and 940 profiles with ThinLTO. Record exact-binary device checks
  and the default BC7 accuracy limitation in the MultiPGO report.

- Skip redundant viewport transform computation and avoid comparing changed
  viewports twice when recording commands.
- Retain conservative FP32 contraction behavior after an Xclipse 940 shading
  experiment showed no consistent benefit.
- Record Ludashi limit, image readback and paired CPU benchmark results.
- Publish a release candidate for testing. RE3 memory stability and the
  reported system reboot remain under investigation.


## Quasar 0.5.8 candidate

- Correct BO VA rollback and destruction to unmap each mapping with its original range.
  Track allocations only after global-list insertion succeeds. Add host regression tests.
- Investigate reported system reboots. The cause remains unconfirmed.

- Use checked 64-bit offsets for command-buffer linear suballocations. Avoid
  doubling a BO beyond its 32-bit address space and test boundary cases.

- Allow BCn storage sharing for mutable images with a nonempty view-format
  list containing only the original format. Keep separate raw blocks for
  unrestricted or mixed-format views.
- Update the BC7 policy test for the independent BC5 alias flag. The rc5
  Android workflow stopped at this host test before building the driver.

- Share compatible BC5 and ASTC backing storage by default when the ASTC
  carrier is selected. Keep the existing EAC alias default separate and
  preserve raw blocks for mutable images. The normal carrier policy is unchanged.
- Extend host tests for independent BC5 alias policies and mutable images.
  The rc5 builds reuse the previous PGO profile and need RE3 device testing.

- Preserve original BCn blocks for images used as transfer sources, host
  transfers, storage, block views, aliases, sparse bindings or external memory.
- Remove the image-wide carrier-copy epoch, which could incorrectly skip
  decoding after partial copies and added work to every draw and dispatch.
- Trim parked command BOs and recheck allocation accounting before rejecting
  a guarded allocation. Add opt-in BCn backing details to memory logs.
- Add host regression tests for raw-block preservation and cache trimming.
  The rc4 builds reuse the previous PGO profile and still need RE3 testing.

- Update Mesa to `2492e146dd0c5260a7180ae1cfcd73e09ebc69bc`.
- Fix shader-arena failure cleanup under the allocator mutex and include
  effective BCn storage policy in the Xclipse 940 pipeline-cache identity.
- Add host regression tests and a separately labeled, lossy BC5Compact
  Android comparison build. The normal texture policy is unchanged.
- Document the 0.4.9T-era BC5 carrier difference and the pending RE3
  device comparison in the [memory comparison](docs/releases/0.5.8-memory-comparison.md).
- Update the vendored Mesa base to `0a4f0972f5525da54036064696faa2a91cf161e1`.
- Release oversized command-buffer suballocations and copy scratch on Xclipse
  940 when resetting a command buffer. Honor the release-resources reset flag
  for both upload and scratch allocations.
- Avoid allocating a second BC6H decoded plane when a nonempty image format
  list excludes the other signedness.
- Keep the release unpublished pending a representative RE3 memory comparison
  against v0.4.9T and stability testing.

- Restore live Android memory-headroom reporting through `VK_EXT_memory_budget`
  and the existing large-BO admission guard by default on Xclipse 940. The
  budget is advisory. The guard may reject new allocations beyond its fixed
  memory/GTT caps. Neither policy reclaims existing BOs. `QUASAR_MEMORY_LIMITS=0`
  disables both and restores the RADV estimate.
- Keep the existing compact, lossy BC7 carrier policy and exact-decoding opt-in.
- Add host regression coverage for the default and explicit memory-budget
  override, and run it in Android and Linux CI.
- Reuse the prior Xclipse 940 PGO profile. No new training is claimed.

See the [release notes](docs/releases/0.5.8.md) and
[validation matrix](docs/releases/0.5.8-validation.md).

## Quasar 0.5.7

- Restore the compact BC7-to-BC3 carrier as the default on Xclipse 940 to reduce
  texture backing memory. Keep decoded BC4-BC7 storage available with
  `QUASAR_940_BCN_EXACT=1`.
- Include the BC7 storage policy in the 940 pipeline-cache identity and add a
  selector regression test for the default and exact opt-in.
- Build Android ARM64 PGO and no-PGO packages and Linux glibc ARM64 packages
  with X11 and Wayland in CI. The existing PGO profile is reused and was not
  retrained on this source revision.

See the [release notes](docs/releases/0.5.7.md) and
[validation matrix](docs/releases/0.5.7-validation.md).

## Quasar 0.5.6

- Preserve valid GFX10.3 auto-index state across repeated non-indexed draws.
- Evaluate the Xclipse 940 post-draw color-buffer flush policy once per draw.
- Add process CPU time for command recording and support queue-idle and
  frames-in-flight benchmark runs.
- Drop a per-dword push-constant prototype after alternating measurements showed
  higher recording cost. It is not part of the release candidate.
- Train a source-matched Xclipse 940 PGO profile on offscreen scenes and
  command-recording workloads.
- Provide Android ARM64 ThinLTO builds with PGO and without PGO. Build and
  package-check the Linux glibc ARM64 ICD with X11 and Wayland in CI.
- Record five-round Draw, Stable, and Fill measurements. PGO lowers the median
  recording time for Stable and Fill relative to no-PGO and raises it for Draw.

See the [release notes](docs/releases/0.5.6.md) and
[validation matrix](docs/releases/0.5.6-validation.md).

## Quasar 0.5.5

- Add Xclipse graphics-stream task and mesh execution, including bounded indirect batches, variable draw counts and per-command-buffer scratch reuse.
- Translate mesh-only indirect draws into packed graphics-stream records. Reserve the required shader ABI registers and preserve draw IDs.
- Decode mutable BC6H signed and unsigned views into separate carriers. Prefer exact decoded storage on the 940 by default and keep lossy memory profiles opt-in.
- Validate Android multi-plane YUV layouts and import distinct plane file descriptors where supplied.
- Add source-derived Xclipse 550, 950 and 960 profiles and extend model policies. Hardware validation for these models remains pending.
- Add host and device regression probes for task payloads, multidimensional grids, indirect counts, draw IDs and BC6H signedness.
- Train a new Xclipse 940 PGO profile and retain ThinLTO for Android and glibc builds.

See the [release notes](docs/releases/0.5.5.md) and [validation matrix](docs/releases/0.5.5-validation.md).

## Quasar 0.5.4

- Invalidate push-constant register state across shader, pipeline, secondary, generated-command and meta boundaries.
- Extend conservative query synchronization to Xclipse 540 and 940, and add a host test covering all four models.
- Bound compute loop unrolling on Xclipse 540 and 920.
- Remove the unpopulated BC6H shadow-image path and its remaining decoder references.
- Correct yearless Winlator log timestamp parsing and isolate the standalone native-DLL test runner from automatic discovery.
- Retain Android and glibc ThinLTO builds and reuse the earlier 940 PGO profile. No new hardware training was performed.

Full task/mesh emulation and additional compatibility work remain open. See the
[release notes](docs/releases/0.5.4.md) and [validation matrix](docs/releases/0.5.4-validation.md).

## Quasar 0.5.3

- Extended Xclipse texture descriptor filtering and R4G4 sampled-format support across the four supported models.
- Suppressed redundant dynamic-state and push-constant updates while preserving pipeline-driven dirty state.
- Added bounded instanced ZPP for the 530 and 920, and a 530 metadata CP DMA path for small fills.
- Disabled Xclipse MSAA DCC and color fast clears, and limited advertised Xclipse sample counts to 1, 2 and 4.
- Extended Xclipse float-atomic CAS lowering to all four models and bindless images, and enabled the existing software FP64 path for the 540.
- Added separate decodes for opposite-sign mutable BC6H views and host policy tests for the changed paths.
- Retained the existing Android and glibc ThinLTO builds, X11/Wayland WSI and earlier PGO data. No new hardware training was performed.
- Added the comparison and validation matrix. Hardware, CTS and game testing remain pending.

See the [release notes](docs/releases/0.5.3.md) and [validation matrix](docs/releases/0.5.3-validation.md).

## Quasar 0.5.2

- Added a Linux glibc ARM64 ICD build with X11, Wayland and headless WSI.
- Enabled ThinLTO in Android ARM64 and Linux glibc release builds. Release builds reuse the existing Xclipse 940 PGO profile. The profile was trained on an earlier source revision and was not retrained for 0.5.2.
- Added per-model Xclipse binning and conservative ZPP policies for 530, 540 and 920. The new binner path is opt-in. The existing Quasar 940 path and its higher ZPP cap are preserved.
- Added opt-in per-draw VRS for Xclipse 530, 540, 920 and 940. It is restricted to single-sample, depth-tested draws with shaders classified as safe.
- Added a bounded exact-loop NIR unroll policy for Xclipse 530. The existing 940 compute unroll path is preserved.
- Avoided repeated GFX10.3 index-type writes after auto-index draws when the instance-packing state has not changed.
- Kept Quasar's existing BCn, memory aliasing, task/mesh, cooperative-matrix and compatibility paths. Xclipse 940 task-shader exposure remains opt-in.
- Added host tests for VRS, model-specific ZPP/binning and draw-state policies, plus a NIR loop-unroll unit test in CI.
- No support was added for Xclipse 550, 950 or 960.

See [release notes](docs/releases/0.5.2.md) and the [feature and validation matrix](docs/releases/0.5.2-validation.md).
