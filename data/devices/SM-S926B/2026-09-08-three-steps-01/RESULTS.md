# Step 1: bounded SSBO input index 1 reference

Observed on SM-S926B RQCWC05E23D: Samsung reference shader
`words[16] = words[1] + 1u` returned `13579be0` for input `13579bdf`,
with zero mismatches. This is vendor execution, not the independent backend.
Full ioctl returns/errno (including vendor failures) remain in reference.log;
reference.json records the exact remote command and exit status.

Comparing all 65536 program bytes with
`../2026-09-08-ssboread-reference-01/capture/cs-001-map-009-h10-va100040000.bin`
finds exactly one changed DWORD: offset 0x1c, e0500000 -> e0500004.
New SHA256: CAD0F8E2F65D63F9DCBE5CA2EC1CFE3A6FFE98ABA99D961B6DE2DBB2E1D5BE80.
IB inspection still finds SH[2e13]=6, SH[2e42]=00050000 and
SH[2e41]=00040140. No new calling convention is required by this reference.

Inference to test next: the observed alternative word implements input index 1
under the existing SSBO convention. This is NOT a general offset/ISA encoding
claim. Index 1 plus 2, dynamic indices and other indices remain unvalidated.

Reproduce from repository root (choose fresh output/remote paths):

```powershell
./radv-xclipse940/scripts/build-reference.ps1 -OutputDirectory radv-xclipse940/build-index1-reference-20260908-01 -SsboRead -AddOne -InputIndex 1
```

Push the three build outputs as recorded in reference.json's remote directory;
run its exact command with LD_PRELOAD capture enabled and pull capture/.
This step added default-zero InputIndex to the reference build/shader/host seed
so the old reference path remains unchanged. Captured code remains provenance;
the next step must generate bytes in C without reading these files and establish
CS/fence/readback independently. No evidence has been removed or overwritten.
