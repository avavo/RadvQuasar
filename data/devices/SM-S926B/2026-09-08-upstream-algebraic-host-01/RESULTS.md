# Cycle 2: upstream identities, not new ISA

Mesa nir_opt_algebraic plus copy propagation, constant folding and DCE now iterate
to a fixed point before the existing Xclipse recognizer. Strict Windows/Android
builds passed. 50/50 live host checks passed (results.json): x*1, x^0 and SSBO[1]
neutral arithmetic reduce to accepted programs, while live x^2 and prior negative
cases remain rejected. Six equivalent forms have matching FNV fingerprints.
Existing 36 host checks pass. No hardware was connected; Android build is not
an execution claim. Raw and canonical dumps distinguish removed ops from native
support: multiplication/XOR are NOT implemented in the encoder.

Next validation gap: fingerprints are weaker than full program comparison.
Add a compile-only exclusive binary output to the existing test client, then
compare all 65536 bytes of transformed shaders with direct proven forms. This is
test evidence infrastructure, not new compiler machinery. C exclusive fopen is
already used in sgpu-ssbo-client; reuse that pattern instead of inventing a format.
