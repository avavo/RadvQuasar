# `packages/` — on-device test packages

- `radv_xclipse_s24_package/` — ADB test package (`bin/`, `etc/`, `hw/`,
  `scripts/`, `meta.json`). See its `README.md` and `scripts/verify.sh`.
- `radv-xclipse940-eden-fixed/` — Eden/loader test fixture
  (`libvulkan_radeon.so`, `libc++_shared.so`, `meta.json`).

Prebuilt `.so` files inside these packages are **git-ignored** (NDK runtime,
local driver builds). Rebuild via `radv-xclipse940/scripts/build-android.ps1`
(see `radv-xclipse940/BUILDING.md`) and distribute binaries via GitHub
Releases, not via git.
