# Quasar

![Quasar logo](quasar/assets/quasar-logo.jpg)

Quasar is an experimental Android Vulkan driver for Samsung Xclipse GPUs. It
adapts Mesa RADV, NIR and ACO to the Samsung graphics kernel and compatible
custom-driver loaders. The experimental profiles cover Xclipse 530, 540, 920 and 940.

## Quasar 0.5.1

The Android ARM64 package is [Quasar_0.5.1.zip](dist/Quasar_0.5.1.zip). The source
is based on [Mesa 27.0.0-devel](https://gitlab.freedesktop.org/mesa/mesa/-/commit/83f308a58e9c16c5730690944be77f639149bb1d).
The separate [Linux ARM64 glibc package](dist/Quasar_0.5.1_glibc_aarch64.zip) has an
[installation guide](docs/glibc.md). Build records for
[Android](quasar/radv-integration/vendored-mesa-v051/build-validation.json) and
[glibc](quasar/radv-integration/vendored-mesa-v051/build-validation-glibc.json)
identify the source profile and package hashes.

This release updates Xclipse 530 and 920 compatibility paths, Vulkan extension
advertising and memory reporting. Android builds use ThinLTO and reuse the
previous Xclipse 940 PGO profile. Device testing and Vulkan CTS remain pending.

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
