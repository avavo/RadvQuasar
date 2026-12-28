# Quasar

![Quasar logo](quasar/assets/quasar-logo.jpg)

Quasar is a Vulkan driver for Samsung Xclipse GPUs on Android and Linux. It
adapts Mesa RADV, NIR and ACO to the Samsung graphics kernel and compatible
custom-driver loaders. The source includes profiles for Xclipse 530, 540, 550, 920, 940, 950 and 960.
Hardware validation is recorded separately for each model.

## Quasar 0.5.8 candidate

The current rc8 candidate corrects BO VA unmapping and allocation rollback.
The reported system reboot remains under investigation. See the
[reboot investigation](docs/investigations/system-reboots-20261228.md).
The candidate preserves raw BCn blocks when an image may be read,
reinterpreted or aliased. It can share matching BC5 and ASTC backing storage
when ASTC is already selected, including mutable images whose view list
contains only the original format.
It also checks linear command-buffer allocation ranges with 64-bit offsets.
It retains the command-buffer reset, BC6H storage and shader-arena fixes.
A separate Android BC5Compact comparison build uses lossy ASTC for eligible
BC5 UNORM textures. The normal build keeps the existing texture policy.

The earlier candidate showed high memory use in RE3 on the S24+. The new
changes have host policy tests, and RE3 device validation remains pending. See the
[memory comparison](docs/releases/0.5.8-memory-comparison.md). No
v0.5.8 release has been published. See the [candidate notes](docs/releases/0.5.8.md)
and [validation matrix](docs/releases/0.5.8-validation.md).

## Quasar 0.5.7

The Xclipse 940 default now keeps BC7 in a compact BC3 carrier to reduce
texture backing memory. This carrier is lossy. Exact decoded BC4-BC7 storage
remains available with `QUASAR_940_BCN_EXACT=1`. The change is independent of
PGO, and the existing PGO profile was reused rather than retrained.

See the [release notes](docs/releases/0.5.7.md) and
[validation matrix](docs/releases/0.5.7-validation.md). Device validation of
this revision is reported separately and is not inferred from earlier builds.

Download the [v0.5.7 release assets](https://github.com/avavo/RadvQuasar/releases/tag/v0.5.7).

## Quasar 0.5.6

The release provides Android ARM64 PGO and no-PGO builds with ThinLTO, a Linux
glibc ARM64 package with X11 and Wayland WSI, and compact source with manifests
and SHA-256 checksums. It adds GFX10.3 auto-index state reuse and reports CPU
command-recording time separately.

The fresh PGO profile and both local Android binaries were validated on an
Xclipse 940. PGO measured lower recording CPU time than no-PGO for Stable and
Fill, with a higher Draw median. The 940 comparison still shows a gap to the
reference driver. The [benchmark report](docs/releases/0.5.6-940-benchmarks.md)
contains five-round measurements. The [validation matrix](docs/releases/0.5.6-validation.md)
lists exact evidence and pending tests. No v0.5.6 results are inferred for the
Xclipse 530, 540, or 920.

Download the [v0.5.6 release assets](https://github.com/avavo/RadvQuasar/releases/tag/v0.5.6).

Download the [v0.5.5 release assets](https://github.com/avavo/RadvQuasar/releases/tag/v0.5.5).
The release includes Android ARM64 and Linux glibc ARM64 ICDs, X11 and Wayland
support in the Linux package, compact source, manifests and SHA-256 checksums.

The previous v0.5.5 revision adds graphics-stream task and mesh execution on Xclipse,
bounded GPU-generated indirect batches, dual BC6H signedness views and
multi-plane Android image import handling. A fresh Xclipse 940 PGO profile
is used with ThinLTO for both release targets. See the
[release notes](docs/releases/0.5.5.md) and
[comparison and validation matrix](docs/releases/0.5.5-validation.md) for
measured coverage and remaining work. Tests on the 940 do not establish
validation of the other models.

## Quasar 0.5.4

Download the [v0.5.4 release assets](https://github.com/avavo/RadvQuasar/releases/tag/v0.5.4).
The release provides Android ARM64 and Linux glibc ARM64 ICDs, including X11 and
Wayland in the Linux package, compact source, manifests and SHA-256 checksums.

This revision improves push-constant invalidation, extends conservative query
synchronization to all four supported Xclipse models and bounds compute loop
unrolling on the 540 and 920. It removes an unpopulated BC6H shadow image.
Full GFX-stream task/mesh emulation remains unfinished. See the
[release notes](docs/releases/0.5.4.md) and
[validation matrix](docs/releases/0.5.4-validation.md) for the remaining gaps.

Both builds reuse the earlier Xclipse 940 PGO profile and use ThinLTO. Hardware,
CTS, game compatibility and performance validation remain pending.

## Quasar 0.5.3

Download the [v0.5.3 release assets](https://github.com/avavo/RadvQuasar/releases/tag/v0.5.3).
The release provides Android ARM64 and Linux glibc ARM64 ICDs, including X11 and
Wayland in the Linux package, plus a compact source archive and SHA-256 sums.

The release retains the Mesa 27.0.0-devel base and the four Xclipse
profiles. It updates texture filtering, command-state tracking, query-sensitive
rendering policies and BC6H mutable-view handling. See the
[release notes](docs/releases/0.5.3.md) and
[feature and validation matrix](docs/releases/0.5.3-validation.md) for the
scope and remaining limitations.

Both release builds use ThinLTO and reuse an earlier Xclipse 940 PGO profile.
The profile was not trained on 0.5.3. Build manifests describe compilation and
packaging. Hardware validation, Vulkan CTS, game compatibility and performance
measurements remain pending for this revision.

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
