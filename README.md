# Quasar — experimental Vulkan backend for Samsung Xclipse 940

Quasar is an evidence-driven, experimental GPU backend for Xclipse 940 / Exynos
2400. Former project name: RadvXclipse. It is not a production Vulkan ICD.

## Current state

Direct SGPU compute submission, GPU fence completion and CPU readback are
verified on the SM-S926B. A deliberately restricted Mesa SPIR-V → NIR path
and an independently emitted, capture-derived shader profile also run on-device.

Persistent sessions support post-fence program/data-BO rebind. More
importantly, the first real Vulkan path is now proved on the SM-S926B:
`Vulkan → RADV → NIR → Quasar → RADV shader upload/COMPUTE_PGM → Xclipse 940`.
With `RADV_QUASAR_INSTALL=1`, the audited shader `B[id] = A[id] + 1` uses two
SSBOs and 64 lanes, installs Quasar machine code (`program_installed=1`,
`aco_compiled=0`) and completes queue submit/readback with 64/64 correct values
and intact guards. The normal ACO path remains the default and also passes.

This is a functional Vulkan compute slice, not a production Vulkan ICD. The
Quasar install path is opt-in and fail-closed for one audited NIR/ABI shape;
unsupported shaders do not fall back silently to ACO.

Addressing A/B is experimental: explicit points through byte offset0x20008
have been verified with resources up to256KiB. This is not proof of a complete
ISA or a generic compiler. NIR keeps its existing exact whitelist.
Graphics, WSI and a production-complete driver remain out of scope.

- [Current status](PORT_STATUS.md)
- [Technical current-status index](docs/current-status.md)
- [RADV 920 audit and integration report](data/devices/SM-S926B/2026-09-19-radv-integration-01/RESULTS.md)
- [RADV installs and executes Quasar code](data/devices/SM-S926B/2026-09-19-radv-quasar-install-01/RESULTS.md)
- [256KiB/bit17 evidence](data/devices/SM-S926B/2026-09-14-ab-resource256-01/RESULTS.md)
- [Roadmap](ROADMAP.md)
- [Build guide](quasar/BUILDING.md)
- [RADV integration overlay](quasar/radv-integration/README.md)

## Layout

- `quasar/`: active source, headers, scripts, tests, profiles and engineering docs.
- `archive/radv-xclipse940/build-*/`: immutable historical build snapshots.
- `archive/radv-xclipse940/deps-nir-20260907/`: existing Mesa/toolchain cache; not rebranded upstream code.
- `data/devices/`, `evidence/`, `reports/`: device evidence and dated reports.
- `vendor/`, `packages/`, `archive/`: third-party inputs and historical artifacts.
- `docs/`: engineering documentation.

Historical names, recorded commands and hashes are deliberately retained in
evidence. SGPU, Xclipse, Mesa, RADV and Samsung ABI symbols keep their actual
technical names; renaming the project does not rename hardware or upstream code.

## Build

Run from the repository root with the Android NDK available. Always choose a
new output directory for experiments.

```powershell
./quasar/scripts/build-submit-client.ps1 -SsboEncoding -OutputDirectory quasar/build-submit-local-01
./quasar/scripts/build-nir-client.ps1 -HostOnly -ConstructorTests -OutputDirectory quasar/build-nir-host-local-01
```

The NIR script reuses `quasar/deps-nir-20260907` by default; use
`-Dependencies`, `-MesaSource`, `-MesaArchive` and `-MesaBuild` to select a
different verified Mesa source/build pair.
See [BUILDING.md](quasar/BUILDING.md) for device validation and limitations.

## Evidence and licensing

An ioctl success alone is not GPU execution. Require completion, observable
readback, guards and controls; preserve raw errors and unavailable diagnostics.
See [evidence policy](docs/validation-and-evidence.md).

Project code/docs retain their existing MIT license and attribution. Samsung
source, firmware and proprietary binaries retain their own licensing; see
[NOTICE.md](NOTICE.md), [vendor](vendor/README.md) and
[license inventory](source-analysis/license-inventory.md).
