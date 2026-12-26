# Quasar 0.5.0 integration review

## Source inputs

The RE4 V4 archive contributes shader allocation, cache bounds, Android buffer import and Gralloc checks. CPU V7.4 contributes BO lifetime, submission locking and queue changes. XPC-08 contributes opt-in ACO telemetry and offline analyzers. The overlapping BO and shader files were merged with the existing project source. Historical reports remain evidence for their original builds.

The AP source manifest had a stale hash for `radv_buffer.c`. Git commit `d4ce8ef0df2b4682ddc5534ac770a764f22008d2` records the subsequent 4 KiB sparse-buffer experiment. The 0.5.0 manifest pins the checked-in version.

## Mesa and build

The source is based on the official Mesa commit
`83f308a58e9c16c5730690944be77f639149bb1d` after the 26 December upstream refresh. Local Quasar changes were
reconciled with upstream changes, including Vulkan runtime, shader arenas,
queue preambles, command submission and Android allocation interfaces.
The [source manifest](../../quasar/radv-integration/vendored-mesa-v050/source.json)
records the inputs and build identity. The Android build targets API 34 on
AArch64 using NDK r29 and glslang 16.6.0. The release build uses no ThinLTO.
The Android ARM64 release build completed. ELF architecture and the ICD export,
ZIP integrity, seven XPC host analyzers, the BC7 reference comparison, the
Xclipse policy and shader-cache failure-path host checks passed. The [build record](../../quasar/radv-integration/vendored-mesa-v050/build-validation.json)
contains the exact hashes. The [release ZIP](../../dist/Quasar_0.5.0.zip) is
experimental and has no recorded hardware or Vulkan CTS result.

## Device logs

- Bio4, December 21 and 22. Winlator reports a failed initial swapchain allocation with `STORAGE` usage and retries without it. The logs identify AV and AW candidates respectively. Android property access denials and missing `amdgpu.ids` occur in both. The captured lines do not establish a driver crash or validate a swapchain fix.
- BOTWRecomp, December 17. The Xclipse 940 log reports a null-address SIGSEGV with three offsets in `vulkan.quasar.so` after frame 517. It also reports nearest sampling for format 100. A candidate 0.4.9 library has an instruction sequence at the reported offset
that matches the shader-part cache lookup in a symbol-bearing local build. The
candidate instruction dereferences the cache operations pointer. The log does
not identify the loaded library by build ID, so this is a likely location and
the root cause remains unconfirmed. The lookup now returns failure for a missing
cache or a failed local/global set insertion, allowing command recording to
report an error. A focused host test covers these paths. A new BOTW run is
needed to confirm the behavior.
- Xclipse 530. BC7-to-ASTC 4×4 is lossy. The default now uses the decoded RGBA carrier. `QUASAR_530_BC7_ASTC=1` retains the experimental comparison path. Rendering and memory use require validation on a 530 device.

Other available non-Machlator log files were screened for crashes, hangs and timeouts. One December 15 log reports a GPU hang and a December 16 digest reports a SIGSEGV. Their evidence is version-specific. No physical device validation is claimed for 0.5.0.
