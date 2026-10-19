# Quasar

Quasar is an experimental Vulkan driver for Samsung Xclipse 940 GPUs in
Exynos 2400 devices. It adapts Mesa RADV to the Samsung graphics kernel and
Android driver loading environment, using Mesa NIR and ACO for general graphics
and compute shaders.

The project combines an in-repository Mesa source tree, Xclipse compatibility
work, texture format handling, and reproducible Android GPU probes. Development
and device validation currently focus on the Galaxy S24+ (SM-S926B). Other
Xclipse models are outside the validated support scope.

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

The active Mesa tree lives in [`mesa/`](mesa/); a new build does not require a
separate checkout or replaying the historical patch series. Quasar-specific
code, shaders, and test tools live in [`quasar/`](quasar/). Source manifests pin
the upstream base and build inputs.

BC1–BC3 use the hardware texture decoder. The current experimental 0.4.6 MM
Memory r2 profile uses a BC3 carrier for BC4 UNORM and ASTC fast8 for BC5 UNORM
2D/3D, with measured losses and exact decoded alternatives. BC6H defaults to
RGBA16F and BC7 to RGBA8. BC7→BC3/shared storage and BC6H RGB9E5 are opt-in.
See [BCn defaults and variables](docs/bcn-configuration.md), the
[latest package](packages/quasar940-adrenotools/quasar4-mm-memory-20261018/README.md),
and the [r2 review and open limits](docs/investigations/mm-memory-r2-review-20261019.md).
The restricted Quasar compiler backend remains optional; general workloads use ACO.

Device results distinguish CPU-reference checks, paired image comparisons,
capability queries, unsupported cases, and performance measurements. Passing
synthetic Vulkan probes does not establish game compatibility or general FPS
gains. See the [runtime investigation](docs/investigations/own-bcn-runtime-20261015.md)
for the current limits of Box64, FEX, Wine/Proton, DXVK, and vkd3d-proton testing.

## Contributing and project information

[Roadmap](ROADMAP.md) · [Port milestones](status/PORT_STATUS.md) ·
[Repository layout](docs/repository-layout.md) · [Contributing](CONTRIBUTING.md) ·
[Security](SECURITY.md) · [Code of conduct](CODE_OF_CONDUCT.md)

## Credits and licensing

Quasar builds on Mesa and the work of its contributors, including AMD and Intel.
JimVulkan's [RADV Xclipse port](https://github.com/JimVulkan/radv-xclipse)
provided porting contributions and a useful reference during development.
Replacing individual implementations does not erase their history or establish
clean-room provenance. Original licenses and required notices are retained.

See [LICENSE](LICENSE), [NOTICE.md](NOTICE.md), and the notices shipped with each
third-party component. Samsung, Xclipse, Vulkan, and other project and product
names belong to their respective owners.
