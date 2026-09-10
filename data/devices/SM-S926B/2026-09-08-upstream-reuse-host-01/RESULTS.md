# Upstream reuse: three completed offline cycles, hardware gate pending

## Outcome

The backend now reuses Mesa constant folding and algebraic simplification rather
than implementing additional SPIR-V semantics or neutral machine operations.
Six newly accepted source forms compile to exactly the same 65536 program bytes
as their direct forms. SSBO index1 output also matches the independently emitted
file previously executed in three-steps-02. This is byte equality, NOT a new GPU
execution. No device appears in adb-devices.log; no submit was attempted.

Completed cycles, each documented before the next:

1. [Investigation and folding](../2026-09-08-upstream-reuse-01/RESULTS.md):
   nir_opt_constant_folding admitted local constant expressions and computed
   known indices. 43 host checks passed; old binary rejects the same new fixtures.
2. [Algebraic simplification](../2026-09-08-upstream-algebraic-host-01/RESULTS.md):
   upstream identities plus a fixed-point pass loop admitted neutral arithmetic.
   50 host checks passed; unsupported live operations remain rejected.
3. Exclusive compile-only --emit-program output plus full byte comparisons:
   57/57 live host checks, 123/123 evidence audits (all prior 120 retained), and
   rebuilt encoder boundary tests pass. A repeated output path is rejected without
   changing the file. Windows and Android builds pass -Wall -Wextra -Werror.
   git diff --check passes. Audit tests inspect evidence, not hardware.

| New form | Mesa work | Exact native equivalent |
| --- | --- | --- |
| push + (local32 + local34) | constant evaluation | push + 66 |
| push + (localffffffff + local2) | uint32 constant wrap | push + 1 |
| SSBO[local3 - local2] + 1 | constant index evaluation | SSBO[1] + 1 |
| (push * 1) + 1 | algebraic identity | push + 1 |
| (push XOR 0) + 2 | algebraic identity | push + 2 |
| ((SSBO[1] + 0) * 1) + 1 | repeated canonicalization | SSBO[1] + 1 |

Raw and canonical NIR dumps prove the transforms occur inside Mesa, e.g. imul
appears in raw identity-mul NIR and disappears before Xclipse lowering. This does
not establish native multiplication or XOR support. Computed index2, live XOR2,
SSBO[1]+2 and all existing unsupported resource/ALU cases still reject.

## Reused infrastructure and Xclipse boundary

Direct reuse (A), unchanged Mesa 24.3.4 libnir:
src/compiler/nir/nir_opt_constant_folding.c and generated algebraic pass from
nir_opt_algebraic.py (identity rules e.g. iadd0/imul1). The existing frontend
already uses spirv_to_nir, return lowering, inlining, local-vars-to-SSA, copy
propagation, DCE and validation/dumping. Copy propagation, folding, algebraic and
DCE now iterate to a fixed point. No duplicated opcode evaluator was added.

Adaptable (B), not integrated: nir_deref.h get_const_offset/build_deref_offset
helpers compute semantic offsets with layout callbacks. They cannot establish
which Xclipse encoding represents that offset. Keep the current resource-layout
checks until additional captured offsets are proven. src/util/register_allocate.h
offers graph coloring, register classes/conflicts and serialization, but requires
the backend to supply register count/classes, liveness and interference. Those
Xclipse constraints are not established, so adding a dummy allocator is not progress.

Reference (C): src/amd/vulkan/radv_shader.c pass sequencing (folding/algebraic
loop), not the full RADV compiler policy. src/compiler/nir/nir_schedule.h provides
backend dependency/delay callbacks and pressure policy, not Xclipse hazard facts.
No scheduling pass was enabled without those constraints.

Incompatible as machine implementation (D): ACO/AMD and Freedreno/IR3 encodings,
register conventions and hazard models. No such code was copied. Mesa was not
patched. Xclipse lowering, emitter bytes and SGPU ABI remain unchanged this turn.
Only frontend pass orchestration, diagnostic export and test coverage changed.

## Reproduction and artifacts

Run from C:/Users/alvaro/Documents/radv; choose fresh paths for every rerun.
Pinned Mesa builds/dependencies are the same as three-steps-03. Build manifests
contain compiler commands, source snapshots and binary hashes. Test *.command.json
contains exact arguments/returncode; results.json hashes SPIR-V and exported
programs. stdout/stderr preserve raw/canonical NIR and frontend rejection codes.
Windows ENOTSUP differs numerically from Android: preserve raw codes, don't relabel.

```powershell
$py='C:/Users/alvaro/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
$shaderTools='C:/Users/alvaro/AppData/Local/Android/Sdk/ndk/27.0.12077973/shader-tools/windows-x86_64'
./radv-xclipse940/scripts/build-nir-client.ps1 -HostOnly -OutputDirectory radv-xclipse940/build-nir-reuse-host-20260908-01
./radv-xclipse940/scripts/build-nir-client.ps1 -MesaBuild radv-xclipse940/deps-nir-20260907/build-android-repro -OutputDirectory radv-xclipse940/build-nir-reuse-android-20260908-01
& $py radv-xclipse940/tests/run_nir_host.py --ssbo --ssbo-index1 --folding --algebraic --export-programs --client radv-xclipse940/build-nir-reuse-host-20260908-01/sgpu-nir-client.exe --shader-tools $shaderTools --output data/devices/SM-S926B/2026-09-08-upstream-reuse-host-01
& $py -m unittest discover -s radv-xclipse940/tests -p '*evidence.py'
git diff --check
```

## Next gate, not completed

Connect S926B and use the existing test-nir-device.ps1 runner with the newly built
Android client, identity-ssbo.spv and add-1.spv as ReferenceSpirv. That supplies
normal/different/wrap/control cases, fence, guards, context queries and logs.
Then capture SSBO[2]+1 with exactly one offset change before changing any encoding.
The native addressing rule remains the highest-priority unknown; [2] and [1]+2
remain rejected. No fresh fault/reset absence, GPU completion or generic addressing
is claimed here. Historical GPU proof is still three-steps-03. User-provided
completion percentages are not treated as measured feature coverage.
