# Quasar — experimental Vulkan backend for Samsung Xclipse 940

Quasar is an evidence-driven, experimental GPU backend for Xclipse 940 / Exynos
2400. Former project name: RadvXclipse. It is not a production Vulkan ICD.

## Current state

Direct SGPU compute submission, GPU fence completion and CPU readback are
verified on the SM-S926B. A deliberately restricted Mesa SPIR-V → NIR path
and an independently emitted, capture-derived shader profile also run on-device.

Persistent sessions now support post-fence program rebind and isolated data-BO
rebind with descriptor patching and BO-list replacement. A borrowed-NIR API
lets a future RADV pipeline hand canonical Mesa NIR to Quasar without
transferring ownership; that exact boundary has reached the GPU on the S926B.
No Vulkan/RADV object has called it at runtime, so this is not a functional
Vulkan driver.
The audited Jim/Mesa 26.2.1 fork now also builds its complete Android/aarch64
RADV ICD (839/839). That is a host-only build result; the 920-configured ICD
has not been loaded on the Xclipse 940.
An opt-in shadow hook at `radv_compile_cs` also compiles and links Quasar into
that ICD (843/843). It is off by default and does not replace the ACO program.

Addressing A/B is experimental: explicit points through byte offset0x20008
have been verified with resources up to256KiB. This is not proof of a complete
ISA or a generic compiler. NIR keeps its existing exact whitelist.
Graphics, WSI and a production-complete driver remain out of scope.

- [Current status](PORT_STATUS.md)
- [Technical current-status index](docs/current-status.md)
- [RADV 920 audit and integration report](data/devices/SM-S926B/2026-09-19-radv-integration-01/RESULTS.md)
- [256KiB/bit17 evidence](data/devices/SM-S926B/2026-09-14-ab-resource256-01/RESULTS.md)
- [Roadmap](ROADMAP.md)
- [Build guide](quasar/BUILDING.md)
- [RADV shadow overlay](quasar/radv-integration/README.md)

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
