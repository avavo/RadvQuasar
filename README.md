# Quasar

![Quasar logo](quasar/assets/quasar-logo.jpg)

Quasar is an experimental Android Vulkan driver for Samsung Xclipse GPUs. It
adapts Mesa RADV, NIR and ACO to the Samsung graphics kernel and compatible
custom-driver loaders. The experimental profiles cover Xclipse 530, 540, 920 and 940.

## Quasar 0.5.0

The ARM64 package is [Quasar_0.5.0.zip](dist/Quasar_0.5.0.zip). The source is
based on [Mesa 27.0.0-devel](https://gitlab.freedesktop.org/mesa/mesa/-/commit/83f308a58e9c16c5730690944be77f639149bb1d).
The [Linux ARM64 glibc package](dist/Quasar_0.5.0_glibc_aarch64.zip) has a separate [installation guide](docs/glibc.md). The [build record](quasar/radv-integration/vendored-mesa-v050/build-validation.json)
identifies the exact binary and source profile. The [R3 and R12 review](docs/investigations/quasar-050-xclipse-r3.md)
describes the rendering and submission changes. Device testing remains pending.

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
