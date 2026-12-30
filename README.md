# Quasar

![Quasar logo](quasar/assets/quasar-logo.jpg)

Quasar is a Vulkan driver for Samsung Xclipse GPUs on Android and Linux. It
adapts Mesa RADV, NIR and ACO to the Samsung graphics kernel and compatible
custom-driver loaders. The source includes profiles for Xclipse 530, 540, 550, 920, 940, 950 and 960.
Hardware validation is recorded separately for each model.

## Quasar 0.5.9

[QAS-07 Round 16 closure](docs/migration/qas07/README.md) records the
upstream evidence and its validation limits.

The Android ARM64 package combines the Xclipse 540 and 940 PGO profiles with
ThinLTO. The existing profiles were reused. QAS-01 through QAS-07 analysis
modules and native QNIL event hooks are integrated with the 14:28 source
baseline. The QNIL policy endpoint controls observation modules only.

See the [release notes](docs/releases/0.5.9.md) for configuration, RDR2
investigation and validation limits. RDR2 gameplay on the packaged binary has
not been validated.

## Quasar 0.5.8 release candidate

The [rc14 prerelease](https://github.com/avavo/RadvQuasar/releases/tag/v0.5.8-rc14)
includes an Android ARM64 driver built with one combined Xclipse 540 and 940
PGO profile and ThinLTO. The original 940-profile package remains available
for comparison. The combined package is a single ICD for supported GPUs.

Both profiles were trained on the rc14 source using synthetic workloads.
The combined driver has targeted device checks on the Galaxy A56 and S24+.
See the [MultiPGO report](docs/releases/0.5.8-multi-pgo.md) for results,
the BC7 limitation and reproduction steps. RE3 memory use and reported
system reboots remain unverified. A stable release is still pending.

See the [candidate notes](docs/releases/0.5.8.md),
[validation matrix](docs/releases/0.5.8-validation.md) and
[memory comparison](docs/releases/0.5.8-memory-comparison.md).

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
