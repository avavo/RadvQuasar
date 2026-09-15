# Roadmap

Local update (2026-09-06): Stage 2 now has compilable native GTT/CPU/VA and
PRIME/libdrm import probes. The legacy import type was incorrect (1 vs 2).
Device execution passed native memory, both import paths, imported VA and
CPU-signalled sync_file/context lifecycle on SM-S926B. Stage 3 still requires a
real GPU submission and completion fence. See [findings](LOCAL_FINDINGS.md).
The exact Stage 3 UAPI fields and safe experiment order are recorded in
[CS_BRINGUP.md](CS_BRINGUP.md).

## Stage 1 — discovery

- identify Xclipse profile
- open render node
- load SGPU userspace symbols
- verify read-only device discovery

## Stage 2 — memory/VM

- map the real SGPU BO allocation ABI
- validate VA range semantics
- validate userptr/import/export behavior
- establish page-size and address-width rules

## Stage 3 — submission

- map SGPU command-submission structures
- validate context creation and priority
- validate IB/chunk encoding
- validate timeline/fence semantics

## Stage 4 — RADV integration

- integrate SGPU winsys into the exact RADV source tree
- preserve NIR/ACO where ISA-compatible
- introduce explicit Xclipse hardware profiles
- add device-fault/reset handling

## Stage 5 — rendering

- clear/copy test
- triangle test
- textures and descriptors
- compute workloads
- synchronization and barriers

## Stage 6 — Android

- Vulkan loader/ICD integration
- AHardwareBuffer import/export
- WSI
- Winlator validation
- Eden validation
