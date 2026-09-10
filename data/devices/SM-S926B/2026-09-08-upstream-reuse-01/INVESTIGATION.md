# Upstream reuse investigation before implementation

Current proven boundary: three-steps-03, SSBO input indices 0 (+1/+2) and 1
(+1 only). ADB device listing is empty in this session; no new offset encoding
can be validated. Percentage estimates in the request are not measured coverage.

Mesa 24.3.4 source under radv-xclipse940/deps-nir-20260907/mesa-24.3.4:

| Class | Component | Reuse and boundary |
| --- | --- | --- |
| A direct | src/compiler/nir/nir_opt_constant_folding.c | SSA constant evaluation using Mesa opcode semantics; already linked in libnir. No Xclipse encoding. |
| A direct | src/compiler/nir/nir_opt_algebraic.py, generated pass | Identity/canonical algebra rules; use pass, never duplicate rules in frontend. |
| A direct | nir_copy_prop, nir_opt_dce, nir_validate_shader | Existing canonicalization/validation; repeat after transformations. |
| B adaptation | nir_deref.h constant offset helpers | Need supported layout/type callbacks and resource checks; computing a semantic byte offset does not prove machine encoding. Defer until more hardware offsets observed. |
| C reference | RADV NIR pass sequencing | Driver policy/options differ; select universal passes, do not copy complete pipeline. |
| C reference | Mesa register allocation/scheduling infrastructure | Requires Xclipse register classes, constraints, dependencies and latency evidence; current fixed kernel needs no allocator. Not integrated. |
| D incompatible | AMD ACO / Adreno IR3 machine selection | Not evidence for Xclipse ISA or scheduling; do not reuse encodings. |

First implementation: constant folding at the existing NIR frontier; test locally
computed constants/indices reduce to the already proven kernel. Preserve raw and
canonical dumps, compare output fingerprints with original accepted fixtures and
exercise rejected cases. Second cycle: algebraic identity simplification if first
cycle passes, validating that new syntax does not admit unsupported machine ops.
No new SPIR-V parser, ISA encoder, graphics/WSI or resource ABI is required.
