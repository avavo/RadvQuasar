# Cycle 1: upstream constant folding

Integrated Mesa nir_opt_constant_folding after copy propagation and before DCE.
No arithmetic interpreter or addressing rules added to Xclipse. Strict host build
build-nir-fold-host-20260908-01 succeeded. Live fixture runner in
../2026-09-08-upstream-fold-host-01 passed 43/43 checks: original 36 checks plus
constant-expression literal, uint32 constant wrap, computed index1, rejected
computed index2 and three generated-program fingerprint equivalence checks.
Raw/canonical dumps and exact argv/exit codes are preserved by the runner.

The previous client rejects the same new positive SPIR-V fixtures (see *-before.log),
isolating the effect of Mesa folding. This expands accepted source syntax, not
machine operations. FNV fingerprints match established direct forms; not a fresh
GPU run or a cryptographic byte comparison. ADB has no attached device.

Next cycle: reuse Mesa algebraic identities and iterate canonical passes so that
neutral arithmetic does not need Xclipse encodings. Preserve unsupported live
arithmetic rejection and compare the resulting programs with proven direct forms.
