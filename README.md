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

The current source imports Mesa **27.0.0-devel**, commit
[`1c3e49ad4118`](https://gitlab.freedesktop.org/mesa/mesa/-/commit/1c3e49ad4118ad03836b2c8e5c1b6ac949b08dc2),
replacing the 15 October base. The [refresh report](docs/investigations/mesa-refresh-20261030.md)
records the source identity, integration changes and validation limits.
The active tree is [`mesa/`](mesa/); Quasar modules and probes are in
[`quasar/`](quasar/). Historical patch series require their original revisions.

The build helper now selects the current manifest by default and offers
`re9-debug` and `re9-perf` variants. Both compile in the RE9 memory settings:
eligible BC7 2D images retain only ASTC 12×12, BC4/BC5 share compatible storage,
unsigned BC6H uses RGB9E5, and the reported driver ID defaults to RADV.
Debug uses O2 and memory logging; Perf uses O3 with that log off.
The general `default` variant retains BC7→BC3 and automatic Wrapper ID selection.
These are lossy experimental formats, with fallbacks for ineligible images.
See [configuration](docs/bcn-configuration.md) and [build instructions](quasar/BUILDING.md).

The [RE9 package and comparison record](packages/quasar940-adrenotools/re9-debug-perf-20261030/README.md)
belongs to the earlier Mesa base: 14 native Debug/Perf image pairs matched,
but the native timing comparison did not demonstrate consistent GPU improvement
or a game FPS gain. Those binaries are not silently replaced by the Mesa 27 import.
The Mesa shader cache already chooses a writable application directory automatically;
`VKD3D_SHADER_CACHE_PATH` remains a separate container variable, as requested.
Wrapper and Wine settings cannot safely be compiled into the Android GPU driver.

The [current provenance review](reports/audits/quasar-current-20261030/README.md)
removes an unused ASTC swizzle helper and preserves required hardware/interface
code and notices. Lexical comparisons do not establish zero Jim ancestry or
clean-room authorship. Older implementation reviews and package evidence remain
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

Quasar builds on Mesa and the work of its contributors, including AMD and Intel.
JimVulkan's [RADV Xclipse port](https://github.com/JimVulkan/radv-xclipse)
provided porting contributions and a useful reference during development.
Replacing individual implementations does not erase their history or establish
clean-room provenance. Original licenses and required notices are retained.

See [LICENSE](LICENSE), [NOTICE.md](NOTICE.md), and the notices shipped with each
third-party component. Samsung, Xclipse, Vulkan, and other project and product
names belong to their respective owners.
