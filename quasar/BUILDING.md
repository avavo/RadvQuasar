# Building Quasar for Android arm64

The active source profile is Quasar v0.5.3 on Mesa
`83f308a58e9c16c5730690944be77f639149bb1d` (**27.0.0-devel**).
The [0.5.3 manifest](radv-integration/vendored-mesa-v053/source.json) pins
the source inputs and build settings. Android release builds use ThinLTO
and the reused Xclipse 940 PGO profile. Linux glibc builds use X11 and Wayland
WSI, ThinLTO, and the same reused profile. The profile was not retrained for
0.5.3. The [Linux glibc guide](../docs/glibc.md) covers the separate ARM64 ICD.
Hardware validation remains pending.

For glibc, use `quasar/scripts/ci-build-glibc.py` on a Linux build host. Its
release defaults enable ThinLTO and reuse the existing Xclipse 940 profile.
Use `--no-thin-lto` or `--no-pgo` only for controlled comparison builds.
For experimental Xclipse controls, see the [release notes](../docs/releases/0.5.3.md).

Prerequisites include Git, Python with Meson/Mako/PyYAML, Ninja, Android NDK r29,
glslang 16.6.0, Flex and Bison. On Windows, install WinFlexBison and add its directory to PATH. From the repository root, use a fresh output directory.

```powershell
python quasar/scripts/mesa-source.py
./quasar/scripts/build-vendored-mesa.ps1 `
  -OutputDirectory C:/work/quasar-050-release `
  -GlslangDirectory C:/tools/glslang-16.6.0/bin `
  -PythonPackages C:/tools/python-packages `
  -Ninja C:/tools/python-packages/bin/ninja.exe `
  -BuildVariant release
```

Use `-Jobs 1` on a host with limited memory. The build record identifies
toolchain settings and the generated library hash. Historical profiles require
their matching source revisions.

| `-BuildVariant` | Optimization | Default memory log |
| --- | --- | --- |
| `default` (omitted) | debugoptimized / O2 | off |
| `re9-debug` | debugoptimized / O2 | on |
| `release` / `re9-perf` | release / O3 | off |

Use separate output directories for each variant. All variants use
`QUASAR_RAM=0` by default. Set `QUASAR_RAM=1` in
the game environment to activate the v0.4.9 RE9 memory settings.
Per-option environment/property overrides remain available.
RE9 uses `WRAPPER_EMULATE_BCN=0` and `DISABLE_BCN_COMPUTE=1`
outside the driver. Keep `VKD3D_SHADER_CACHE_PATH` in the container; it configures
the Windows vkd3d cache, independently of Mesa's automatic Android cache.
`RADV_XCLIPSE_DRIVER_ID=auto` or `samsung` restores the corresponding identity
policy. The RE9-specific 2048 MiB heap is
not a universal game setting; `RADV_XCLIPSE_HEAP_MB=0` removes it. The reported
RDR2 failure is on a different device from the laboratory query, so its selected
driver must be identified first. See [BCn configuration](../docs/bcn-configuration.md).

`release` and `re9-perf` enable ThinLTO by default; use `-NoThinLto` to produce
a comparison build without it. `-ThinLto` enables it for the other variants.
Mesa classifies LTO as experimental, so keep each build in its own output
directory.

For a profile-guided build, start with `-GenerateProfile`, run that instrumented
driver on the target through representative gameplay, and set `LLVM_PROFILE_FILE`
to a writable path ending in `-%m-%p.profraw`. Merge the resulting files with
the NDK's `llvm-profdata merge`, then pass the merged file as `-ProfileData` to a
fresh build with the same source and flags. The build record includes the
profile digest. Profiles from another repository or source revision do not
represent this build reliably, so collect them against the exact Quasar source
and flags. PGO reduces compiler and driver CPU cost but cannot remove the
first-use hitch for a shader that has never been compiled or cached.

[Refresh evidence](../docs/investigations/repository-refresh-20261102.md) applies only
to its recorded hashes. The [earlier Debug/Perf deliveries](../packages/quasar940-adrenotools/re9-debug-perf-20261030/README.md)
used the previous Mesa base. Their device results do not validate a new build.
Historical manifests require matching repository revisions; supplying an old
manifest to current source correctly fails identity verification.

Build the BCn probe with `build-bcn-pattern-probe.ps1`. The seeded runner
`run-bcn-seeded-regression.py` tests deterministic compressed inputs against
the independent Mesa CPU oracle. Loader, material, RGB, PVRTC, and wider native
controls supplement it. A successful build alone is not device validation.

`package-vendored-mesa.py` requires matching library, source identity, native
records, materials, and clean-build evidence. It creates a driver ZIP and a
local source/evidence archive. `install-vendored-runtime.py` supports a separate
loader slot, configuration backup, and verified file transfer.

For v0.4.4, the packaging gate also requires hash-bound command-buffer memory
controls and paired native workload timings. `run-driver-performance.py`
rotates driver order and records clocks without forcing them. Diagnostic
`--driver-env` and `--workload` selections are separate cohorts and cannot
replace the complete release matrix. `capture-memory-pressure.py` collects
read-only traces without launching or modifying apps; raw traces stay local.

General graphics and compute use ACO. On Xclipse 940, cross-half wave64
permutations use the lane-read fallback by default because the native
`v_permlane64_b32` path is unreliable on Xclipse. `QUASAR_WAVE64_FALLBACK=0`
or `debug.quasar_wave64_fallback=0` disables it for A/B; the device cache UUID
includes this setting. `RADV_QUASAR_INSTALL=1` enables the restricted
experimental installer and is not the normal runtime default.

Historical profiles and patch series remain under `quasar/radv-integration/`.
They require matching repository revisions and source inputs; do not apply them
on top of the current tree. [Versions and legacy work](../docs/status/VERSIONS.md)
links the dated packages, build profiles, and evidence.

For the October 18 profile, `validate-re4-auto-profile.py` binds ten executable/
override cases and two native graphics controls to the stripped library hash.
`package-re4-auto-profile.py` refuses a mismatched validation. These dated
helpers use the original laboratory output paths; configure them for your host.
`QUASAR_ADB_SERIAL` selects the ADB target and `QUASAR_DEVICE_SERIAL` supplies
the expected hardware identity for checks. Test runners record temperatures
without automatic thermal/battery pauses; they do not change Android controls.
See the [checkpoint](../docs/investigations/quasar-045-re4-checkpoint-20261018.md).

For MM Memory r2, `run-spiderman-alias-controls.sh` executes the focused BCn
matrix and `evaluate-spiderman-alias-controls.py` interprets its logs. Its
existing 96-PASS report includes lossy comparisons and has open evaluator
issues; read the [19 October review](../docs/investigations/mm-memory-r2-review-20261019.md)
before treating it as a release gate. Game validation on the exact r2 library
is still open. [BCn configuration](../docs/bcn-configuration.md) documents the
current runtime defaults and opt-in memory modes.
