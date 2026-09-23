# Quasar — experimental Vulkan backend for Samsung Xclipse 940

Quasar is an evidence-driven, experimental GPU backend for Xclipse 940 / Exynos
2400. Former project name: RadvXclipse. It is not a production Vulkan ICD.

## Current state

Direct SGPU compute submission, GPU fence completion and CPU readback are
verified on the SM-S926B. A deliberately restricted Mesa SPIR-V → NIR path
and an independently emitted, capture-derived shader profile also run on-device.

Persistent sessions support post-fence program/data-BO rebind. More
importantly, the real Vulkan path is proved on the SM-S926B:
`Vulkan → RADV → NIR → Quasar → RADV shader upload/COMPUTE_PGM → Xclipse 940`.
With `RADV_QUASAR_INSTALL=1`, `B[id] = A[id] + 1` over two SSBOs installs
Quasar machine code (`program_installed=1`, `aco_compiled=0`) and completes
queue submit/readback with every lane correct and guards intact. The normal
ACO path remains the default and also passes.

The launch configuration is derived rather than fixed. `COMPUTE_PGM_RSRC1/2/3`
come from the register high-water marks of the program just emitted, the
user-SGPR and workgroup layout RADV published, and a named Xclipse 940
profile — so a different shader gets a different configuration. A `1×1×1`
shader emits `exec_size=64`, `num_vgprs=1` and `RSRC3=0x80000020`, against
`72`, `2` and `0x80000030` for the 64-lane one, and both run correctly.
Workgroups from 1 to 1024 invocations in X and packed `8×8×1` local IDs are
verified on device. TGID.x is measured in `s3`; an eight-workgroup grid also
executes and produces distinct checked outputs. Local Z, TGID.y/z and wave32
are refused with a named reason.
Every bit of the derivation, with its evidence status, is in
[quasar/docs/radv-quasar-abi.md](quasar/docs/radv-quasar-abi.md).

This is a functional Vulkan compute slice, not a production Vulkan ICD. The
Quasar install path is opt-in and fail-closed. The proven subset includes
three set-0 SSBO bindings, sequential ALU with 3–4 VGPRs, the principal
32-bit integer operations, one VCC predicate/select and TGID.x. Unsupported
shaders do not fall back silently to ACO.

Addressing A/B is experimental: explicit points through byte offset0x20008
have been verified with resources up to256KiB. This is not proof of a complete
ISA or a generic compiler. NIR keeps its existing exact whitelist.
The P5 compute milestone is closed with its remaining limits classified.
Graphics work has started on the first triangle. It does not render through
Quasar yet, but the identical harness now passes through Samsung's stock
driver (`fs_invocations=1152`, 1152 red pixels, 2944 black pixels, no wrong
pixels or guard violations). A rootless DRM interposer captured the stock
PM4 and shader BOs: the stock pre-raster shader uses direct primitive export
without LDS, while ACO/Quasar uses generic NGG lowering with LDS and a
different user-SGPR ABI. Six Quasar repeats remain at `clip_primitives=1
fs_invocations=0`; a single non-reproducible 312-fragment run still wrote no
pixels and is explicitly NOT PROVEN. See the
[P6.2 report](data/devices/SM-S926B/2026-09-22-p62-graphics-capture-01/RESULTS.md).
The project also gave its Xclipse chips their own names — **Magellan**
(940, formerly "Mariner"), **Titan** (530), **Voyager** (920) — with a
corrected, purely textual Vulkan `deviceName`. See
[quasar/docs/xclipse-naming.md](quasar/docs/xclipse-naming.md). WSI and a
production-complete driver remain later work.

- [Current status](PORT_STATUS.md)
- [P5 compute closure](data/devices/SM-S926B/2026-09-20-p5-final-01/RESULTS.md)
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
