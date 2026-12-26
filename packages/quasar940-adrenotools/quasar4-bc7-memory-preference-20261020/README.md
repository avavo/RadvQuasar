# BC7 memory candidate — 20 October 2026

Experimental Xclipse 940 / Android API 34 package. The explicit combination
of compressed mode 2, BC7 alias and BC7 ASTC8 now prefers the eligible BC3
alias path. Other defaults and all 34 texture SPIR-V programs are unchanged.

Library SHA-256:
`1ec21e2658fd0e6882c6bd5b3377bd30f781f1c6be164e271caa4d33e5037f37`.

ZIP: `Quasar-BC7-Memoria-Candidato-20261020.zip`, 5,176,329 bytes.
SHA-256: `f10b48cbd3ed62fe85af801c5e1e74558ecae5e7fb73cfe0bf91ad6620573151`.
The ZIP and accompanying TXT were verified in PC Downloads and phone Download.
The launcher selection was not changed.

The final binary passes 17 paired sampled-image comparisons and scoped
allocation/cache/lifetime controls in 54 native processes. Thirty of the
34 CPU-reference quality results remain FAIL, equally on both sides, due to
existing lossy paths; pair equality is not an exact-quality claim.
Game crash resolution, prolonged sessions, 8 GB devices and FPS remain unverified.

No new interlock, pageable-memory, progress-marker or BC6H ASTC HDR support
is advertised. The rejected interlock experiment is excluded from this binary.
No game logs were collected.

See [configuration TXT](Quasar-BC7-Memoria-Candidato-20261020-LEIA-ME.txt),
[investigation](../../../docs/investigations/bc7-memory-preference-20261020.md),
[validation](validation.json), [package hashes](package-validation.json)
and [structured evidence](../../../docs/reports/bc7-memory-preference-20261020/README.md).
Reproduce using the matching source profile in `quasar/BUILDING.md`.
