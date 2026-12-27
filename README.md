# Quasar

![Quasar logo](quasar/assets/quasar-logo.jpg)

Quasar is an experimental Android Vulkan driver for Samsung Xclipse GPUs. It
adapts Mesa RADV, NIR and ACO to the Samsung graphics kernel and compatible
custom-driver loaders. The experimental profiles cover Xclipse 530, 540, 920 and 940.

## Quasar 0.5.2

Download the [v0.5.2 release assets](https://github.com/avavo/RadvQuasar/releases/tag/v0.5.2).

Release assets include Android ARM64, Linux glibc ARM64 with X11 and Wayland WSI,
and a compact source archive. The source remains based on
[Mesa 27.0.0-devel](https://gitlab.freedesktop.org/mesa/mesa/-/commit/83f308a58e9c16c5730690944be77f639149bb1d).
See the [release notes](docs/releases/0.5.2.md), [GPU feature and validation
matrix](docs/releases/0.5.2-validation.md), and [glibc installation guide](docs/glibc.md).

Android and glibc release builds enable ThinLTO and reuse the existing Xclipse
940 PGO training profile. That profile was trained on an earlier Quasar source
version and was not retrained for 0.5.2. The build records confirm compilation
and packaging only. They do not represent new PGO training or hardware
validation on this release. Hardware testing and Vulkan CTS remain pending.

Vendor binner and ZPP paths for Xclipse 530, 540 and 920 are opt-in. VRS and
Xclipse 940 task shader exposure are also opt-in. See the [release notes](docs/releases/0.5.2.md)
for controls and the [validation matrix](docs/releases/0.5.2-validation.md)
for per-model scope.

## Getting started

- [Build for Android ARM64](quasar/BUILDING.md)
- [Read the documentation index](docs/README.md)
- [Check current status and limitations](docs/status/STATUS.md)
- [Read the BCn configuration guide](docs/bcn-configuration.md)
- [Explore packages and installation notes](packages/README.md)

Load the package through a compatible custom-driver loader such as the
AdrenoTools integration in Winlator. It does not replace Android's system GPU
driver. Use the source and binary hashes when comparing test results.

## Contributing

Read the [contribution guide](CONTRIBUTING.md), [code of conduct](CODE_OF_CONDUCT.md)
and [security policy](SECURITY.md). See [contributors](CONTRIBUTORS.md) for
project credits and [NOTICE](NOTICE.md) for third-party provenance.

## Licensing

Project-owned code and documentation use the [MIT License](LICENSE). Mesa and
other components retain their respective notices and licenses. See [NOTICE](NOTICE.md) and [public distribution](PUBLIC_DISTRIBUTION.md).
