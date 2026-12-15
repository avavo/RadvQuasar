# Quasar

Quasar is an experimental Vulkan driver for Samsung Xclipse GPUs. It adapts Mesa
RADV to the Samsung graphics kernel and Android driver loading environment,
using Mesa NIR and ACO for general graphics and compute shaders.

## Getting started

- [Build the Android arm64 driver](quasar/BUILDING.md).
- [Find packages and installation information](packages/README.md).
- [Check current support and known issues](status/STATUS.md).
- [Browse versions and legacy work](status/VERSIONS.md).

Packages are loaded through a compatible custom-driver loader, such as the
AdrenoTools integration used by the Winlator laboratory. They do not replace
Android's system GPU driver. A package's validation report identifies the exact
library hash that was tested.

## Source and development

The current source profile is **Quasar v0.4.9AH**, based on Mesa
**27.0.0-devel** at [327149eb7eb](https://gitlab.freedesktop.org/mesa/mesa/-/commit/327149eb7eb47c6dcf67e9a618ee5597312f4f11).
The [source manifest](quasar/radv-integration/vendored-mesa-v049ah/source.json)
pins the current inputs. AH adds a targeted Xclipse 530 swapchain allocation
change after an A55 Control test reported a black screen. The Android ARM64
build and host layout tests passed. On-device video validation remains pending.
See the [A55 WSI review](quasar/docs/xclipse-530-v049ah-linear-wsi.md).
The active Mesa tree is [mesa/](mesa/) and Quasar modules and probes are in
[quasar/](quasar/). Historical profiles remain available for comparison.

Quasar RADV is the only packaged Vulkan driver. `QUASAR_BCN=1` denotes its
standard BCn policy; `QUASAR_RAM=1` opts into the RAM profile (default off), and
`QUASAR_ASTC_12=1` opts BC7 into ASTC 12×12 where supported (default off). See
the [BCn configuration guide](docs/bcn-configuration.md).

On the exact v0.4.9M library, device capability probes passed the minimum
DXVK 3.2.1 and VKD3D-Proton 3.2 gates with `QUASAR_BCN=1` and `QUASAR_RAM=1`.
These probes do not run either translation layer, a game, CTS or presentation. See the
[device record](data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md).

RDR2 evidence remains mixed and version-specific. The v0.4.9i log captures a
watchdog reset; the v0.4.9h capture ends during recovery after a similar
blocked write and timeout. The v0.4.9k BO-residency fix passed focused probes
but was not tested in RDR2. A reported purple-texture regression in the RAM profile
matches the lossy BC7→ASTC 12×12 default that was removed before v0.4.9M;
ASTC 12×12 is now explicit opt-in. No post-fix RDR2 visual or stability run is
recorded, so that fix is not yet confirmed in-game. See the
[RDR2 regression review](docs/investigations/rdr2-reinicio-jim-20261212.md)
and [FauxVkTest comparison](docs/investigations/faux-comparacao-20261212.md).

Older [v0.4.9b](docs/investigations/quasar-v049b-jimvulkan.md),
[v0.4.9c](docs/investigations/quasar-v049c-xclipse940.md),
[v0.4.9d](docs/investigations/quasar-v049d-device.md) and
[v0.4.9e](docs/investigations/quasar-v049e-fp64.md) reports remain useful as
historical implementation and device evidence. The [provenance review](reports/audits/quasar-current-20261102/README.md)
does not claim zero Jim ancestry or clean-room authorship.

General graphics and compute use Mesa NIR and ACO. Native probes, CPU-reference
quality checks, capability gates and game performance are separate validation
scopes; a passing synthetic check does not establish game stability or Vulkan
conformance.

## Contributing and project information

[Roadmap](ROADMAP.md) · [Port milestones](status/PORT_STATUS.md) ·
[Repository layout](docs/repository-layout.md) · [Contributing](CONTRIBUTING.md) ·
[Security](SECURITY.md) · [Code of conduct](CODE_OF_CONDUCT.md)

## Credits and licensing

[Project contributors and acknowledgements](CREDITOS.md).

Quasar builds on Mesa and the work of its contributors, including AMD and Intel.
JimVulkan's [RADV Xclipse port](https://github.com/JimVulkan/radv-xclipse)
provided porting contributions and a useful reference during development.
Replacing individual implementations does not erase their history or establish
clean-room provenance. Original licenses and required notices are retained.

See [LICENSE](LICENSE), [NOTICE.md](NOTICE.md), and the notices shipped with each
third-party component. Samsung, Xclipse, Vulkan, and other project and product
names belong to their respective owners.
