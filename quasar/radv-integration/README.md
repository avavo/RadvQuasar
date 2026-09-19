# RADV integration overlay

This directory contains the narrow, reviewable overlay for the audited
`JimVulkan/radv-xclipse` commit
`b14b8774b8b139a6f11f0948e499ab8cef663d14` (Mesa 26.2.1).

`0001-quasar-nir-shadow.patch` adds an opt-in build-time seam at the compute
pipeline's canonical NIR boundary. When the resulting ICD is run with
`RADV_QUASAR_SHADOW=1`, non-internal compute NIR is cloned, passed through
Quasar's fail-closed compiler and discarded. RADV still installs its normal
ACO binary. The switch is off by default.

This is intentionally a shadow compiler, not a submission path. It proves that
the two source trees compile and link together without claiming Xclipse 940
runtime compatibility. Do not push or load the resulting 920-configured ICD on
the 940 until an explicit 940 physical-device profile and winsys adapter exist.

Use `../scripts/build-jim-radv-reference.ps1 -ApplyQuasarOverlay
-QuasarSourceDirectory <path-to-quasar-module> ...` on a clean audited checkout.
