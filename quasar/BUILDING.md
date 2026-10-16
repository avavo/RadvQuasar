# Building Quasar for Android arm64

The active build uses the source tree in [`mesa/`](../mesa/), based on Mesa
`3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf` (26.3.0-devel). No separate source
checkout or patch replay is required.

Prerequisites: Git, Python with Meson/Mako/PyYAML, Ninja, Android NDK r29,
and glslang 16.6.0. The reviewed Windows toolchain targets Android API 34 / arm64.
From the repository root:

```powershell
python quasar/scripts/mesa-source.py
./quasar/scripts/build-vendored-mesa.ps1 `
  -OutputDirectory C:/work/quasar-build `
  -GlslangDirectory C:/tools/glslang-16.6.0/bin `
  -PythonPackages C:/tools/python-packages `
  -Ninja C:/tools/python-packages/bin/ninja.exe
```

Choose a fresh output directory. The verifier checks source and Quasar build
inputs, including required file removals. The builder records the toolchain and
AArch64 library identity. The current source profile is
[platform integration / ABI v11](radv-integration/vendored-mesa-port-contract-20261016/README.md).
Its package and validation record are [v0.4.3](../packages/quasar940-adrenotools/quasar4-platform-20261016/README.md).
Use `-Jobs 1` when the host has limited memory available; the final v0.4.3 build
was completed serially after a parallel build exhausted host memory.

Build the BCn probe with `build-bcn-pattern-probe.ps1`. The seeded runner
`run-bcn-seeded-regression.py` tests deterministic compressed inputs against
the independent Mesa CPU oracle. Loader, material, RGB, PVRTC, and wider native
controls supplement it. A successful build alone is not device validation.

`package-vendored-mesa.py` requires matching library, source identity, native
records, materials, and clean-build evidence. It creates a driver ZIP and a
local source/evidence archive. `install-vendored-runtime.py` supports a separate
loader slot, configuration backup, and verified file transfer.

General graphics and compute use ACO. `RADV_QUASAR_INSTALL=1` enables the
restricted experimental installer and is not the normal runtime default.

Historical profiles and patch series remain under `quasar/radv-integration/`.
They require matching repository revisions and source inputs; do not apply them
on top of the current tree. [Versions and legacy work](../status/VERSIONS.md)
links the dated packages, build profiles, and evidence.
