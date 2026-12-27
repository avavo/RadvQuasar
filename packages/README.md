# Quasar packages

Historical package metadata and installation notes are preserved here. The current binaries are available in the [v0.5.4 release](https://github.com/avavo/RadvQuasar/releases/tag/v0.5.4). Older binaries may be available from their matching releases.


Android arm64 custom-driver packages record their library hash, source identity,
validation scope, and installation instructions. A ZIP in Download does not
establish which library a launcher selected.

## Quasar 0.5.4

The [v0.5.4 release](https://github.com/avavo/RadvQuasar/releases/tag/v0.5.4)
contains Android ARM64 and Linux glibc ARM64 packages, compact source, manifests
and checksums. The Linux ICD includes X11 and Wayland. See the
[installation guide](../docs/glibc.md) and
[validation matrix](../docs/releases/0.5.4-validation.md).

## Quasar 0.5.3

The [v0.5.3 release](https://github.com/avavo/RadvQuasar/releases/tag/v0.5.3)
contains the Android ARM64 driver, Linux glibc ARM64 ICD with X11 and Wayland,
compact source, build manifests and SHA-256 sums. The Linux package includes
Wayland WSI in the same ICD. See the [installation guide](../docs/glibc.md)
and [validation matrix](../docs/releases/0.5.3-validation.md).

## Quasar 0.5.2

The [Android ARM64 package](https://github.com/avavo/RadvQuasar/releases/download/v0.5.2/Quasar_0.5.2.zip) contains the custom-driver
library and metadata. The [Linux glibc package](https://github.com/avavo/RadvQuasar/releases/download/v0.5.2/Quasar_0.5.2_glibc_aarch64.zip)
is a separate ICD with X11 and Wayland WSI. The
[compact source package](https://github.com/avavo/RadvQuasar/releases/download/v0.5.2/Quasar_0.5.2_source.zip)
contains the pinned Mesa source, Quasar modules, licenses and release docs.
See the [glibc guide](../docs/glibc.md), the
[Android build record](../quasar/radv-integration/vendored-mesa-v052/build-manifest-android-arm64.json),
the [glibc build record](../quasar/radv-integration/vendored-mesa-v052/build-manifest-glibc-arm64.json)
and the [v0.5.2 release checksums](https://github.com/avavo/RadvQuasar/releases/download/v0.5.2/SHA256SUMS.txt).
Device validation remains pending.

## Quasar 0.5.0

The Android ARM64 package contains `vulkan.quasar.so` and `meta.json`.
Checksums and build information are recorded separately. The build uses Mesa commit
`31ffcd5c6056fe6c07d7fca86ecef1ba7fc49183`. Install it through a compatible
custom-driver loader. The driver has not been validated on a device.
See the [release ZIP](../dist/Quasar_0.5.0.zip),
[build record](../quasar/radv-integration/vendored-mesa-v050/build-validation.json)
and [integration review](../docs/investigations/quasar-050-integration.md).

## Earlier build

Quasar **v0.4.9T** is an earlier source profile. It is based on Mesa
27.0.0-devel and includes the recorded ACO/NIR and Xclipse shader-path changes,
plus opt-in compile profiling. The Android arm64 release build and two-entry
ZIP were verified; T has not been installed or tested on a device. See the
[T manifest](../quasar/radv-integration/vendored-mesa-v049t/source.json),
[build validation](../quasar/radv-integration/vendored-mesa-v049t/build-validation.json),
[release ZIP](../dist/RADV_QUASAR_v0.4.9T.zip) and
[BCn configuration](../quasar/docs/bcn-memory-profiles.md).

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
- [Current status](../docs/status/STATUS.md)
- [Versions and legacy work](../docs/status/VERSIONS.md)
- [Build and validation](../quasar/BUILDING.md)
- [ASTC optimized experimental candidate, host/build tested](quasar940-adrenotools/quasar4-astc-opt-20261019/README.md)
- [BC7 ASTC 8Ã—8 experimental, default off](quasar940-adrenotools/quasar4-bc7-astc8-20261019/README.md)

The [v0.4.9T release ZIP](../dist/RADV_QUASAR_v0.4.9T.zip) is versioned with
the source and build record. Private device logs and temporary build outputs
stay local. Historical package evidence remains version-bound.
