# RADV-Xclipse 940 — Experimental RADV Bring-Up for Samsung Xclipse 940

Experimental, evidence-driven bring-up of a Mesa RADV-style Vulkan path for the
Samsung Xclipse 940 (Exynos 2400, `samsung-sgpu` DRM driver).

> Canonical status: [`PORT_STATUS.md`](PORT_STATUS.md).
> Device results (SM-S926B, 2026-09-06):
> [`data/devices/SM-S926B/2026-09-06-bringup/RESULTS.md`](data/devices/SM-S926B/2026-09-06-bringup/RESULTS.md).
> Roadmap: [`ROADMAP.md`](ROADMAP.md).

## What is validated / what is not

Validated on-device (SM-S926B via ADB, no root, SELinux Enforcing):

- Native SGPU GEM create, CPU map/touch, VA map/unmap, close (10/10 repeats).
- DMA-BUF PRIME import + libdrm corrected import (`handle_type=2`) on
  `system` / `system-uncached` heaps, 4 KiB and 64 KiB.
- VA map/unmap of imported BOs.
- Context creation/destruction, CPU-signalled `sync_file` / syncobj export/import.

Not demonstrated by these probes:

- GPU command submission, fence-by-GPU, compute dispatch, shader execution
  with GPU readback, Eden/WSI integration, or a production-ready Vulkan ICD.
- Packaged `.so` files are build artifacts / test fixtures, not proof of an
  independent working driver.

A legacy handle-type bug (`1` passed to `amdgpu_bo_import` where the bundled
`libdrm_sgpu` requires `2` for DMA-BUF) is audited in
[`radv-xclipse940/docs/LOCAL_FINDINGS.md`](radv-xclipse940/docs/LOCAL_FINDINGS.md).

## Repository layout

```text
README.md / PORT_STATUS.md / ROADMAP.md   canonical entry points
docs/                 structured engineering docs (ch. 00-29 + evidence)
radv-xclipse940/      main engineering scaffold (src, include, tools, tests,
                      scripts, profiles, docs) — see its BUILDING.md
  BUILDING.md         NDK r27 / API 34 / AArch64 build + on-device runbook
  docs/               CS_BRINGUP, LOCAL_FINDINGS, VALIDATION-2026-09-06, …
data/devices/         per-device validated captures (SM-S721B, SM-S926B)
evidence/             raw device captures (device-captures/) + consolidation notes
reports/              analysis reports + raw bring-up report snapshot
source-analysis/      kernel/source inventory and cross-references
packages/             on-device test packages (scripts + manifests;
                      binaries are git-ignored, see packages/README.md)
vendor/               proprietary / device blobs (git-ignored) + open-source
                      kernel snapshot reference (see vendor/README.md)
tools/ / tests/       repo-level probe/test policy (implementation lives in
                      radv-xclipse940/tools, tests)
artifacts/            published plan PDFs
archive/              legacy notes, curated note snapshots, historical docs,
                      repo snapshots — not canonical, kept for provenance
```

Key docs:

- Build & run: [`radv-xclipse940/BUILDING.md`](radv-xclipse940/BUILDING.md)
- CS contract: [`radv-xclipse940/docs/CS_BRINGUP.md`](radv-xclipse940/docs/CS_BRINGUP.md)
- Findings/hashes: [`radv-xclipse940/docs/LOCAL_FINDINGS.md`](radv-xclipse940/docs/LOCAL_FINDINGS.md)
- Validation: [`radv-xclipse940/docs/VALIDATION-2026-09-06.md`](radv-xclipse940/docs/VALIDATION-2026-09-06.md)
- Doc index: [`docs/README.md`](docs/README.md)

## Quickstart (build probes, Windows + NDK)

In `radv-xclipse940/`, with PowerShell:

```powershell
.\scripts\build-android.ps1 -Analyze
.\scripts\test-host.ps1 -Python python
```

Push to device and run (see `BUILDING.md` for the full matrix):

```powershell
adb shell mkdir -p /data/local/tmp/radv-bringup
adb push build-android/. /data/local/tmp/radv-bringup/
adb shell chmod 755 /data/local/tmp/radv-bringup/sgpu-memory-probe /data/local/tmp/radv-bringup/sgpu-import-probe /data/local/tmp/radv-bringup/xclipse-profile-test
```

On-device (`adb shell`):

```sh
cd /data/local/tmp/radv-bringup
timeout 20 ./sgpu-memory-probe --memory > native-memory.txt 2>&1
timeout 20 ./sgpu-import-probe --heap /dev/dma_heap/system-uncached > vendor-import.txt 2>&1
```

## Evidence policy

Every non-trivial claim must link to a report, raw artifact, source path, or
reproduction command. Raw outputs are preserved unedited; interpretations live
in separate documents. A harness/probe name is never evidence that the GPU
operation ran. See [`docs/validation-and-evidence.md`](docs/validation-and-evidence.md).

## License / redistribution warning

`LICENSE` currently grants **no** reuse rights (intentionally, pending a
provenance/license review). Samsung vendor blobs (`vulkan.samsung.so`,
`libdrm_sgpu.so`, kernel snapshots under `vendor/`) are proprietary and
**must not** be pushed to a public repo — they are git-ignored by design.
Pick a project license (and confirm what is redistributable vs. reference-only)
before making this repository public. See `source-analysis/license-inventory.md`.
