# Quasar packages

Android arm64 custom-driver packages record their library hash, source identity,
validation scope, and installation instructions. A ZIP in Download does not
establish which library a launcher selected.

## Current build

Quasar **v0.4.9S** is the current source profile. It is based on Mesa
27.0.0-devel, includes the RDR1 Android WSI fixes, and packages the RADV
library directly. The Android arm64 release build and two-entry ZIP were
verified. Device validation reached the RDR1 first-run privacy screen with
the preceding Q driver build; the final S package has not yet been installed.
See the [S manifest](../quasar/radv-integration/vendored-mesa-v049s/source.json),
[build validation](../quasar/radv-integration/vendored-mesa-v049s/build-validation.json)
and [BCn configuration](../quasar/docs/bcn-memory-profiles.md).

The v0.4.9M library has recorded DXVK 3.2.1 and VKD3D-Proton 3.2 capability
probes with Quasar RADV selected. These checks do not execute DXVK/VKD3D or a
game. See the [device report](../data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md).

RDR2 has no recorded gameplay test on v0.4.9M/N. The current comparison keeps
the watchdog reset, BO-lifetime candidate fix, BC7 color-fidelity change and
remaining validation gap together in the [RDR2 review](../docs/investigations/rdr2-reinicio-jim-20261212.md).

The [2 November source refresh](../docs/investigations/repository-refresh-20261102.md)
changes BC6H/BC7 defaults; historical ZIPs keep their original behavior.

- [RE9 Debug/Perf: delivered identities, defaults and measured comparison](quasar940-adrenotools/re9-debug-perf-20261030/README.md)
- [BC7 default BC3 / ASTC8 override candidate, native probes tested](quasar940-adrenotools/quasar4-bc7-default-20261020/README.md)
- [Loader packages and history](quasar940-adrenotools/README.md)
- [Current status](../status/STATUS.md)
- [Versions and legacy work](../status/VERSIONS.md)
- [Build and validation](../quasar/BUILDING.md)
- [ASTC optimized experimental candidate, host/build tested](quasar940-adrenotools/quasar4-astc-opt-20261019/README.md)
- [BC7 ASTC 8Ã—8 experimental, default off](quasar940-adrenotools/quasar4-bc7-astc8-20261019/README.md)

The [v0.4.9S release ZIP](../dist/RADV_QUASAR_v0.4.9S.zip) is versioned with
the source and build record. Private device logs and temporary build outputs
stay local. Historical package evidence remains version-bound.
