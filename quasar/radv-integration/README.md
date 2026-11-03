# RADV integration profiles

Current source: Mesa **27.0.0-devel**, upstream `a1c054214a4a3fdd260e7925429a0221614f7207`.
Use [the 2 November manifest](vendored-mesa-refresh-20261102/source.json) and
[the current build helper](../BUILDING.md). The source is already vendored;
`default`, `re9-debug` and `re9-perf` select explicit build policies.
See [refresh evidence](../../docs/investigations/repository-refresh-20261102.md).

## Historical overlays


**Historical delivery, 2026-10-14:** [Quasar v0.3.1 — residual review](magellan-quasar4-own-residual/README.md), a pinned 36-patch series with 65 external Quasar inputs on the same Mesa base. The ZIP was transferred to the SM-S926B Download folder with matching hashes. [Delivery record](../../docs/history/quasar-v031-delivery-20261014.md). The sections below describe earlier overlays and their dated results. Apply one complete profile; do not combine historical series with the current manifest.

The earlier integration target was the official Mesa main snapshot
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, whose `VERSION` is
`26.3.0-devel`. Mesa 26.3.0 has not been released/tagged; the exact commit,
not the marketing version alone, is therefore part of the reproducibility
contract.

The consolidated series is **0001–0022** in
[`mesa-26.3-devel/`](mesa-26.3-devel/README.md), which has the ordered table,
the exact apply commands, a from-scratch verification record and the known
issues (0014 needs `git apply --recount`). The visual5 package adds proposed
0023/0024 (Cuphead validated); the newest test package **v0.2.5-geom2** adds
[0025](mesa-26.3-devel/geometry-ngg-only-20261004/README.md): DXVK probes 9/9,
geometry 10/10, 220/220 against Quasar 0019; local games NOT TESTED this session.
External RDR2/Vulkan failed on geom1 and geom2; cause OPEN:
[static GFX audit](../../docs/investigations/rdr2-vulkan/README.md).
The earlier 0016 build rendered 210/220 graphics
scene results identical to the Samsung driver on both the SM-S721B and the
SM-S926B (same Exynos 2400 / `s5e9945` SoC), and DX9–DX12, Vulkan and OpenGL
(Zink) tests on screen in GameNative (SM-S721B). On 2026-10-01 the series was
built from this repository alone and reproduced those results on the S926B.

`mesa-26.3-devel/0001-xclipse940-quasar.patch` is the clean combined port
against that exact snapshot. It contains the Xclipse platform/winsys/compiler
adaptation derived from the audited JimVulkan tree plus the Quasar hook. The
patch applies cleanly to a detached checkout of the commit, builds an AArch64
Android ICD, and is the compute series validated on the SM-S926B.

The three root-level patches remain as the historical overlay for audited
`JimVulkan/radv-xclipse` commit
`b14b8774b8b139a6f11f0948e499ab8cef663d14` (Mesa 26.2.1):

The overlay is split into reviewable stages:

1. `0001-quasar-nir-shadow.patch` adds the canonical NIR seam. With
   `RADV_QUASAR_SHADOW=1`, Quasar compiles a clone and RADV still installs ACO.
2. `0002-quasar-940-profile.patch` adds the exact measured SM-S926B/Xclipse 940
   profile (`s5e9945`, `chip_rev=0x02600200`).
3. `0003-quasar-compute-install.patch` adds the opt-in installation path. With
   `RADV_QUASAR_INSTALL=1`, supported compute NIR is compiled by Quasar,
   wrapped as a RADV legacy shader binary, uploaded by RADV and bound through
   `COMPUTE_PGM_*`. It never invokes ACO for the target shader and fails
   closed when Quasar or the ABI gate rejects it.

   The launch configuration is **derived**, not fixed: `RSRC1/2/3` come from
   the register high-water marks of the program just emitted, the user-SGPR
   and workgroup layout RADV published, and a named Xclipse 940 profile. The
   gate is `sgpu_abi_check_demand()` plus `sgpu_compute_config_derive()`,
   which name the reason for every refusal instead of comparing against one
   remembered kernel. The shader cache is no longer bypassed: the backend
   identity (install mode, ABI version, codegen version, profile digest) is
   mixed into the pipeline hash, so ACO and Quasar entries cannot be confused.
   See `../docs/radv-quasar-abi.md` for the per-bit derivation and the status
   of every claim.

Both switches are off by default. Install mode accepts the measured scalar
32-bit compute subset at wave64: sequential ALU, up to three proven set-0
SSBO bindings, VOP1/VOP2/VOPC plus one VCC predicate and TGID.x. The SM-S926B
matrix covers `N × 1 × 1` for N=1/32/64/128/256/512/1024, packed local IDs
for `8 × 8 × 1`, and an eight-workgroup grid using TGID.x. Z, TGID.y/z,
wave32, spills, CFG, UBO, LDS/barriers, atomics and images remain fail-closed.

`../scripts/check-radv-overlay.sh <radv-src-with-overlay> [cc]` type-checks the
Quasar half of patch 3 against declared RADV types in seconds, without a Mesa
build.

Use `../scripts/build-jim-radv-reference.ps1 -ApplyQuasarOverlay
-QuasarSourceDirectory <path-to-quasar-module> ...` on a clean official
`e1f3f372...` checkout. The defaults select `26.3.0-devel`; passing the old
commit/version explicitly retains the 26.2.1 historical build. The script
records the resulting AArch64 ICD hash in its manifest.

**2026-09-22 incident, for the record.** The `icd.so` this project had used as
its proven compute+graphics baseline for days did not match
`0001-xclipse940-quasar.patch` as tracked at the time -- 284 lines
(`AC_XCLIPSE_940`'s own register-remap gate, the GFX12-style interleaved
viewport path, a 9-dword-per-MRT `CB_COLOR0_*` emission path, two Xclipse-940
`SPI_PS_INPUT_*` workarounds, and a merged-shader high-address register fix)
existed only in a source tree left in a local temp cache
(`%TEMP%/quasar-external-refs/mesa263-patch-verify-01`) from an earlier
session and were never committed. Recovered and merged back in; see
`mesa-26.3-devel/recovered-20260922/` (local recovery snapshot, outside Git)
for the diff against what was tracked, and
[`../docs/graphics-evidence.md`](../docs/graphics-evidence.md) §0i for the
full account. A binary is not reproducible from a repository that does not
contain the source that built it -- treat any `icd.so` called "proven" as
suspect until its exact source is committed, not just referenced.
