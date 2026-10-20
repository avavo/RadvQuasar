# Building Quasar for Android arm64

The active build uses the source tree in [`mesa/`](../mesa/), based on Mesa
`3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf` (26.3.0-devel). No separate source
checkout or patch replay is required.

Prerequisites: Git, Python with Meson/Mako/PyYAML, Ninja, Android NDK r29,
and glslang 16.6.0. The reviewed Windows toolchain targets Android API 34 / arm64.
From the repository root:

```powershell
python quasar/scripts/mesa-source.py --profile quasar/radv-integration/vendored-mesa-bc7-memory-preference-20261020/source.json
./quasar/scripts/build-vendored-mesa.ps1 `
  -OutputDirectory C:/work/quasar-build `
  -GlslangDirectory C:/tools/glslang-16.6.0/bin `
  -PythonPackages C:/tools/python-packages `
  -Ninja C:/tools/python-packages/bin/ninja.exe `
  -SourceProfile quasar/radv-integration/vendored-mesa-bc7-memory-preference-20261020/source.json
```

Choose a fresh output directory. The verifier checks source and Quasar build
inputs, including required file removals. The builder records the toolchain and
AArch64 library identity. The current source profile is
[BC7 memory preference](radv-integration/vendored-mesa-bc7-memory-preference-20261020/source.json),
with 13,045 pinned inputs. The [current evidence](../reports/bc7-memory-preference-20261020/README.md)
includes 24,576 actual-selector host cases, 17 paired-image cases and bounded
upload controls. The delivered candidate used a 121-step rebuild after a full
877-step Android build; the commands above reproduce it from a fresh directory.
Reported game exits remain unresolved. Rejected POPS edits are excluded and
BC6H ASTC HDR remains a separate prototype.

The preceding [ASTC optimization](../docs/investigations/astc-optimization-20261019.md)
has host tests that
compare 1,310,720 BC5 and 65,792 BC7 blocks with exact prior output, independent
Arm decoding and validated 2D/3D SPIR-V. No ADB was used in that earlier round,
as requested; GPU performance remains unmeasured. The build identity is in the
[evidence](../reports/astc-optimization-20261019/README.md).
It extends [contract review r9](../docs/investigations/port-contract-r9-20261019.md),
[residual review r8](../docs/investigations/port-policy-residuals-r8-20261019.md),
[BC7 ASTC 8×8 opt-in](../docs/investigations/bc7-astc8-option-20261019.md)
and the [r7 baseline](../docs/investigations/port-policy-schema-r7-20261019.md), and remains
separate from the latest delivered package,
[0.4.6 MM Memory r2](../packages/quasar940-adrenotools/quasar4-mm-memory-20261018/README.md).
The prior ASTC 8×8 library has eight default-path pairs, 19 option/fallback cases
and six identity/allocation queries on its final binary; 17 of the option
cases compare against the independent Arm decoder. Those device results belong
to its original hash, not this optimized library. CPU quality losses remain.
The r7 baseline's earlier 21 controls and 32 release frames belong to its own
library hash. Game/FPS validation remains separate from these controls.
Both helpers still default to the previous R4 RE4 Auto profile: the explicit
profile arguments above are required for the current tree. An older manifest
cannot reproduce older source without restoring its matching revision.
Use `-Jobs 1` when host memory is limited. No second identical rebuild or
complete v0.4.4 regression is claimed for this checkpoint.
The tested library must match the resulting artifact exactly. The r7 export
map is generated from the canonical ICD lists; its three required ICD exports
and HMI are verified after linking. Use test-port-schema.py for r7; historical
profiles/tests require their matching inputs.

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

General graphics and compute use ACO. `RADV_QUASAR_INSTALL=1` enables the
restricted experimental installer and is not the normal runtime default.

Historical profiles and patch series remain under `quasar/radv-integration/`.
They require matching repository revisions and source inputs; do not apply them
on top of the current tree. [Versions and legacy work](../status/VERSIONS.md)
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
