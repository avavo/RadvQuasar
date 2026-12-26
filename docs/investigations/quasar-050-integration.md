# Quasar 0.5.0 integration review

## Source inputs

The RE4 V4 archive contributes shader allocation, cache bounds, Android buffer import and Gralloc checks. CPU V7.4 contributes BO lifetime, submission locking and queue changes. XPC-08 contributes opt-in ACO telemetry and offline analyzers. The overlapping BO and shader files were merged with the existing project source. Historical reports remain evidence for their original builds.

The AP source manifest had a stale hash for `radv_buffer.c`. Git commit `d4ce8ef0df2b4682ddc5534ac770a764f22008d2` records the subsequent 4 KiB sparse-buffer experiment. The 0.5.0 manifest pins the checked-in version.

## Device logs

- Bio4, December 21 and 22. Winlator reports a failed initial swapchain allocation with `STORAGE` usage and retries without it. The logs identify AV and AW candidates respectively. Android property access denials and missing `amdgpu.ids` occur in both. The captured lines do not establish a driver crash or validate a swapchain fix.
- BOTWRecomp, December 17. The Xclipse 940 log reports a null-address SIGSEGV with three offsets in `vulkan.quasar.so` after frame 517. It also reports nearest sampling for format 100. The exact library and its build ID were not supplied, so the offsets cannot be reliably symbolized. The defensive RE4 changes address several allocation failure paths, but a BOTW fix requires a matching binary and a new run.
- Xclipse 530. BC7-to-ASTC 4×4 is lossy. The default now uses the decoded RGBA carrier. `QUASAR_530_BC7_ASTC=1` retains the experimental comparison path. Rendering and memory use require validation on a 530 device.

Other available non-Machlator log files were screened for crashes, hangs and timeouts. One December 15 log reports a GPU hang and a December 16 digest reports a SIGSEGV. Their evidence is version-specific. No physical device validation is claimed for 0.5.0.
