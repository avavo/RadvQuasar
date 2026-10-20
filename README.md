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

The [20 October BC7-default candidate](docs/investigations/bc7-default-20261020.md)
uses BC3/shared storage by default. Explicit ASTC8 takes priority and disables
BC3 alias. It includes the cold BCn compilation memory fix; 432 sampled textures
pass guarded native controls. Reported game exits and 8 GB sessions remain
unresolved. Interlock/pageable are not newly enabled; the marker extension
already present passes functional checks. The [BC6H HDR r3 prototype](docs/investigations/bc6h-astc-hdr-r3-20261020.md)
reduces synthetic CPU time by 27.6% with identical output, while native HDR
sampling remains unvalidated. [Current provenance audit](reports/audits/quasar-current-20261020/README.md)
retains ten windows and 42 short lines; no zero-Jim ancestry claim is made.

The active Mesa tree lives in [`mesa/`](mesa/); a new build does not require a
separate checkout or replaying the historical patch series. Quasar-specific
code, shaders, and test tools live in [`quasar/`](quasar/). Source manifests pin
the upstream base and build inputs.

BC1–BC3 use the hardware texture decoder. The experimental 0.4.6 MM
Memory r2 profile uses a BC3 carrier for BC4 UNORM and ASTC fast8 for BC5 UNORM
2D/3D, with measured losses and exact decoded alternatives. BC6H defaults to
RGBA16F. The new candidate changes BC7 to BC3/shared storage by default;
the historical r2 package retains RGBA8. BC6H RGB9E5 remains opt-in.
See [BCn defaults and variables](docs/bcn-configuration.md), the
[r2 package](packages/quasar940-adrenotools/quasar4-mm-memory-20261018/README.md),
and the [r2 review and open limits](docs/investigations/mm-memory-r2-review-20261019.md).
The restricted Quasar compiler backend remains optional; general workloads use ACO.

The latest [ASTC encoder optimization](docs/investigations/astc-optimization-20261019.md)
reduces BC5 conversion work using palette histograms and reuses BC7 endpoint
calculations. Host comparisons preserve 1,310,720 BC5 and 65,792 BC7 blocks
exactly. CPU timings improve substantially for BC5 and modestly for most BC7
cases; GPU performance is unmeasured. No ADB was used for this round.

A separate [BC6H→ASTC HDR prototype](docs/investigations/bc6h-astc-hdr-prototype-20261019.md)
passes independent host decoding and 3,585 GPU compute cases. Native HDR
sampling remains unvalidated and the queried formats are unsupported by both
current drivers, so this prototype does not add a runtime option or package.

The [contract review r9](docs/investigations/port-contract-r9-20261019.md)
rewrites preamble PM4 routing, shares eleven geometry decisions, consolidates
the DCC-MSAA gate and removes two unused macros. All 4,981,600 host pairs and
33,600 r8 controls agree, and the fresh Android build passes. Device validation remains pending. The broader scans
retain ten windows and 42 short lines with manual decisions and attribution.

The previous [residual review r8](docs/investigations/port-policy-residuals-r8-20261019.md)
rewrites two remaining compute-ID/streamout integrations. All 33,600 host pairs
agree and the Android build passes; device validation of the new library is pending.
Its broader audit retains 12 reviewed lexical matches and does not certify zero ancestry.

The working source includes the [seventh port-policy round, 19 October](docs/investigations/port-policy-schema-r7-20261019.md),
following [runtime r6](docs/investigations/port-policy-runtime-r6-20261019.md).
Explicit descriptor, hardware-key and metadata contracts, grouped stage/layout
dispatch and canonical export generation move the unchanged context comparator
9 → 0. Namespace/schema changes are disclosed; zero does not certify exclusive
authorship or clean-room origin. Required binary exports and key bytes remain.
The fresh build, host/Android comparisons, 4,242 real NIR cases, real SPIR-V
parser, 21 native controls, 28 BCn pairs and two 16-frame release controls pass
within their recorded limits. Existing BCn CPU quality losses remain.
The delivered MM Memory r2 package retains its original profile and hash.

The current source adds [BC7→ASTC 8×8](docs/investigations/bc7-astc8-option-20261019.md)
through `QUASAR_BC7_ASTC_8X8=1`, default off. It retains the original blocks,
handles partial updates and uses a separate cache identity when enabled.
The fast encoder is lossy; it is separate from the delivered package.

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
