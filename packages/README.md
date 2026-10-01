# `packages/` — on-device test packages

- `radv_xclipse_s24_package/` — ADB test package (`bin/`, `etc/`, `hw/`,
  `scripts/`, `meta.json`). See its `README.md` and `scripts/verify.sh`.
- `radv-xclipse940-eden-fixed/` — Eden/loader test fixture
  (`libvulkan_radeon.so`, `libc++_shared.so`, `meta.json`).

The adrenotools driver packages used for Level 2 (`quasar940-p71a.zip`,
`quasar940-p71b.zip`; the ICD inside is `vulkan.quasar.so`, shown in the app
as "Quasar940-P71"/"Quasar940-P71b") were built on the SM-S721B build machine
and are **not** committed; see `PORT_STATUS.md` and
`data/devices/SM-S721B/2026-09-29-level2-gamenative/RESULTS.md`.

Prebuilt `.so` files inside these packages are committed as test fixtures
(NDK runtime, local driver builds). To rebuild from source, use
`quasar/scripts/build-android.ps1`
(see `quasar/BUILDING.md`).
