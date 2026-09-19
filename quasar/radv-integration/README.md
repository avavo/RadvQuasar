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
   `COMPUTE_PGM_*`. The path verifies the measured descriptor ABI, bypasses the
   normal shader cache, never invokes ACO for the target shader, and fails
   closed when Quasar or the ABI gate rejects it.

Both switches are off by default. Install mode currently accepts only the
audited `B[id] = A[id] + 1` compute shape: two set-0 SSBOs, local size 64 and a
single 64-lane dispatch. It is not a general-purpose shader compiler yet.

Use `../scripts/build-jim-radv-reference.ps1 -ApplyQuasarOverlay
-QuasarSourceDirectory <path-to-quasar-module> ...` on a clean audited checkout.
The script applies all three patches in order, or verifies that each is already
present, and records the resulting AArch64 ICD hash in its manifest.
