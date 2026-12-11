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

Quasar v0.4.9e uses Mesa **27.0.0-devel**, commit
[`327149eb7eb`](https://gitlab.freedesktop.org/mesa/mesa/-/commit/327149eb7eb47c6dcf67e9a618ee5597312f4f11),
and includes the WoW64 submit fixes. The [source manifest](quasar/radv-integration/vendored-mesa-v049e/source.json)
pins the imported Mesa source and Quasar build inputs.
The active tree is [`mesa/`](mesa/); Quasar modules and probes are in
[`quasar/`](quasar/). Historical patch series require their original revisions.

`QUASAR_RAM=0` is the default. It uses the v0.4.8 texture policy,
automatic Wrapper identity and no additional heap cap. Set `QUASAR_RAM=1`
in the game environment to use the v0.4.9 RE9 memory profile. It enables compact
BC7 ASTC 12×12 and unsigned BC6H RGB9E5 where eligible, BC4/BC5 storage sharing,
a 2048 MiB reported heap cap and RADV identity. Restart the game to apply changes.
See [configuration](docs/bcn-configuration.md) and [build instructions](quasar/BUILDING.md).

The [v0.4.9b integration report](docs/investigations/quasar-v049b-jimvulkan.md)
covers the texture descriptor, memory, command recording and Android changes
adapted after reviewing JimVulkan's `1fb017bd`.
The [v0.4.9c report](docs/investigations/quasar-v049c-xclipse940.md) covers the
FP64, image and synchronization changes for Xclipse 940.
The [v0.4.9d report](docs/investigations/quasar-v049d-device.md) records the
device tests, the texture filtering fix and the pending FP64 GPU timeout.
The [v0.4.9e report](docs/investigations/quasar-v049e-fp64.md) records the
FP64 compiler correction and its device tests.

The [RE9 package and comparison record](packages/quasar940-adrenotools/re9-debug-perf-20261030/README.md)
belongs to the earlier Mesa base: 14 native Debug/Perf image pairs matched,
but the native timing comparison did not demonstrate consistent GPU improvement
or a game FPS gain. Those binaries are not silently replaced by the Mesa 27 import.
The Mesa shader cache already chooses a writable application directory automatically;
`VKD3D_SHADER_CACHE_PATH` remains a separate container variable, as requested.
Wrapper and Wine settings cannot safely be compiled into the Android GPU driver.

The [current provenance review](reports/audits/quasar-current-20261102/README.md)
rechecks the refreshed source after the earlier unused ASTC helper removal,
preserving required hardware/interface code and notices. Lexical comparisons
do not establish zero Jim ancestry or clean-room authorship. Older implementation reviews and package evidence remain
available through [version history](status/VERSIONS.md).

General graphics and compute use Mesa NIR and ACO. The restricted Quasar compiler
backend remains optional. Native probes, CPU-reference quality checks and game
performance are separate validation scopes; successful synthetic controls do not
establish RE9 stability, stutter elimination or full Vulkan conformance.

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
