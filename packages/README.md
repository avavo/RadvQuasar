# Quasar packages

Android arm64 custom-driver packages record their library hash, source identity,
validation scope, and installation instructions. A ZIP in Download does not
establish which library a launcher selected.

## Latest committed build

Quasar **v0.4.9N** is the latest committed source profile and build record.
It is based on Mesa 27.0.0-devel and moves ADPF work off the presentation
mutex. Its Android arm64 ThinLTO build and two-entry ZIP passed integrity
checks; device, latency and game tests were not run. See the [N manifest](../quasar/radv-integration/vendored-mesa-v049n/source.json),
[build validation](../quasar/radv-integration/vendored-mesa-v049n/build-validation.json)
and [change notes](../quasar/radv-integration/vendored-mesa-v049n/ADPF-ASYNC.md).

The v0.4.9M library has the latest recorded device capability checks:
DXVK 3.2.1 and VKD3D-Proton 3.2 gates passed on the two Quasar RADV profiles.
The BCnShim default route did not meet those gates. These checks do not execute
DXVK/VKD3D or a game. See the [device report](../data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md)
and [BCn profile guide](../quasar/docs/bcn-memory-profiles.md).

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

Metadata and reviewed public evidence are versioned. Binaries, ZIPs,
source/evidence archives, and private device logs stay local. Historical
package identities, evidence, and required notices are retained.
