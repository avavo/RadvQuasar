# `packages/` — on-device test packages

Active package: [perf-restored](quasar940-adrenotools/perf-restored/README.md),
0001–0029 plus 0033–0039. Performance restored at the user's explicit request;
recent BCn/ASTC 0030–0032 and diagnostic addons remain excluded. Identity
fixes kept. Cuphead title/tutorial screenshots are clean and gameplay was
confirmed correct by the user; exhaustive validation remains pending.
Rollback29 failed visually by user report.
FEX/container settings were not changed. Other packages remain historical.

Disabled experimental candidate: [perf6-r2](quasar940-adrenotools/perf6-r2/README.md)
(0001–0039). Name-based legacy BCn routing fixed in the native reproducer;
24 BC1–BC3 pairs match Samsung exactly. **Cuphead still fails visually in r2.**
[cuphead-upload1](quasar940-adrenotools/cuphead-upload1/README.md) is a bounded
upload-capture diagnostic, not a new visual fix.
[Package index](quasar940-adrenotools/README.md) separates the
geom8 native baseline, failed perf1 experiment and opt-in ASTC control.

- [`quasar940-adrenotools/`](quasar940-adrenotools/README.md) — active metadata
  and delivery index: production 0022, **v0.2.3 / visual5** (0022 + 0023 hang +
  0024 BCn driverID; validated in Cuphead), **v0.2.5-geom2** (visual5 + revised 0025;
  native probes only this session; external RDR2 FAIL, cause OPEN), diag6 and the visual1–4 Cuphead
  diagnostics. Older r2/
  0017–0019 entries are historical; a ZIP in Downloads is not proof of loading.
- [`bcn-layer/`](bcn-layer/README.md) — notes and an alternative patch for the
  launchers' BCn layer (leegao/bcn_layer). The driver fix (0024) makes it
  unnecessary; kept as a reference.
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
