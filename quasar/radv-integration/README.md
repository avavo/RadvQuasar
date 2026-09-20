# RADV integration overlay

This directory contains the narrow, reviewable overlay for the audited
`JimVulkan/radv-xclipse` commit
`b14b8774b8b139a6f11f0948e499ab8cef663d14` (Mesa 26.2.1).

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

Both switches are off by default. Install mode accepts a `load + iadd
immediate + store` shape over up to two set-0 SSBOs, at wave64, with any
`N × 1 × 1` workgroup from 1 to 1024 invocations. Workgroups with Y or Z
extent, wave32, grids of more than one workgroup, and every other operation
are refused. It is not a general-purpose shader compiler yet.

`../scripts/check-radv-overlay.sh <radv-src-with-overlay> [cc]` type-checks the
Quasar half of patch 3 against declared RADV types in seconds, without a Mesa
build.

Use `../scripts/build-jim-radv-reference.ps1 -ApplyQuasarOverlay
-QuasarSourceDirectory <path-to-quasar-module> ...` on a clean audited checkout.
The script applies all three patches in order, or verifies that each is already
present, and records the resulting AArch64 ICD hash in its manifest.
