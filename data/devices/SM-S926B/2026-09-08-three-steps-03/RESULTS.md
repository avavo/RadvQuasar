# Three-step session completed: NIR SSBO input index 1

## Results and stopping point

Three consecutive steps were implemented and documented, each informing the next:

1. [Reference discovery](../2026-09-08-three-steps-01/RESULTS.md): Samsung
   input[1]+1 differs from input[0]+1 only at program DWORD 0x1c.
2. [Encoder and submit](../2026-09-08-three-steps-02/RESULTS.md): independent C
   emission of the observed form, selected input seed/guards, four GPU cases pass.
3. This report: SPIR-V -> Mesa spirv_to_nir -> inspected NIR -> Xclipse IR with
   input_index=1 -> bounded encoder -> SGPU CS -> fence -> correct readback.

NIR input[1]+1 passed all four cases below and matched an explicitly supplied
legacy push+1 shader semantically. Both paths ran through the same submit API.
They do NOT have identical program bytes or input resource ABI. Legacy parsing
of the SSBO shader still rejects it, as before; the separate push reference is
required for the comparison. No Samsung program/capture is loaded by the client.

| Input | NIR output | Legacy output | Guards / fence |
| --- | --- | --- | --- |
| 13579bdf | 13579be0 | 13579be0 | pass / pass |
| 2468ace0 | 2468ace1 | 2468ace1 | pass / pass |
| ffffffff | 00000000 | 00000000 | pass / pass |
| 13579bdf, no dispatch | cafedead unchanged | cafedead unchanged | pass / pass |

The rebuilt client also passed eight cases each for SSBO[0]+2 versus legacy+2
and NIR push+66 versus legacy+66. Thus 24 NIR/legacy submissions plus four direct
encoder submissions passed in steps 2/3: 21 with one-word effects, seven controls
with zero changed words. The vendor reference is additional, separate evidence.

36/36 live host checks passed, including explicit rejection of SSBO[1]+2,
SSBO[2], dynamic addressing, unsupported constants/ops/resources. The C boundary
test checks rejected calls leave bytes untouched, short/null buffers, trailing
guard and exactly one changed DWORD. All 116 prior evidence audits remain passing;
four new audits bring the total to 120/120. These audits inspect preserved logs,
not fresh GPU execution; new live runs are recorded separately above.
Host and Android builds passed -Wall -Wextra -Werror; direct submit build also
ran static analysis. git diff --check passed.

## Implementation boundaries and provenance

Unchanged universal Mesa 24.3.4 frontend/NIR libraries are reused from the existing
pinned build: libvtn, libnir, compiler and Mesa utility dependencies. Raw and
canonical NIR dumps in run.log contain deref_array[1], load_deref, iadd and
store_deref. No Turnip/IR3/Adreno encodings or new Mesa source patches are used.

Xclipse-specific changes: sgpu_nir_lower recognizes exactly constant index 1;
sgpu_shader_ir carries input_index; sgpu-nir-client selects the bounded emitter
and submit input location. The old parser's zero-initialized PUSH path remains
unchanged. The historical enum name SSBO0 is retained for source compatibility;
input_index now distinguishes its two supported indices.

Constants, mov/copy canonicalization, scalar uint32 iadd and simple resource
load/store remain the only bounded arithmetic/dataflow path. Index0 permits +1/+2;
index1 permits +1 only; output remains set0.binding0.words[16], same BO, local
size1x1x1. The push literal subset remains 1/2/64/65/66/0x12345678 in NIR.
Other ops, indices, bindings, dynamic addressing, multiple loads/stores, control
flow, coherent/volatile memory and unobserved combinations are rejected.

Observed: step1's exact word alternative reproduces the reference bytes and the
generated program reads input[1] in the independent backend with verified memory
effect. Refuted as a current limitation: input must always be at index0. Not
refuted: generic offset semantics remain unknown. The tempting hypothesis that
the field accepts arbitrary byte offsets is NOT implemented. Encoding remains
capture-derived even though generation and execution no longer require captures.

## Submission and faults

run.log retains context, handles, all VAs, BO list, IB sizes/alignment, IP/ring,
chunk pointers/types/lengths, raw ioctl returns/errno, seqno and WAIT deadline,
cache operations, memory guards and before/after context queries for every case.
New index1 path: context1, handles1/2/3/4, list1, IB VA08000000 size1024,
alignment32, program100240000, output300080000, descriptor100050000;
IP1/instance0/ring1, one ID1 chunk length_dw8, seqno1/WAIT_CS, no syncobj.
CS/WAIT return0 errno0 and fence complete for all cases. WAIT deadline2s;
outer process timeout40s (direct encoder10s). Context flags/hangs/resets/fault
counts remained zero before/after. No GPU fault/reset indications were found
in collected logcat. Broad regex also matches a HYPER-HAL SF_GPU_MINLOCK hint
timeout at 1788906026, before the NIR run; that is a power hint, not GPU fault
evidence. dmesg is permission denied in all runs, explicitly limiting visibility.

## Reproduction

From C:/Users/alvaro/Documents/radv in PowerShell. Existing Mesa builds are
deps-nir-20260907/build-windows and build-android-repro; their original build
provenance remains in prior NIR reports. All paths below must be fresh when rerun.
Build scripts record commands, hashes and source snapshots. Each ADB capture JSON
records exact remote command, UTC times, serial, raw process exit and log hash.

```powershell
$py='C:/Users/alvaro/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
$shaderTools='C:/Users/alvaro/AppData/Local/Android/Sdk/ndk/27.0.12077973/shader-tools/windows-x86_64'
./radv-xclipse940/scripts/build-nir-client.ps1 -HostOnly -OutputDirectory radv-xclipse940/build-nir-index1-host-20260908-01
./radv-xclipse940/scripts/build-nir-client.ps1 -MesaBuild radv-xclipse940/deps-nir-20260907/build-android-repro -OutputDirectory radv-xclipse940/build-nir-index1-android-20260908-01
& $py radv-xclipse940/tests/run_nir_host.py --ssbo --ssbo-index1 --client radv-xclipse940/build-nir-index1-host-20260908-01/sgpu-nir-client.exe --shader-tools $shaderTools --output data/devices/SM-S926B/2026-09-08-three-steps-03-host
./radv-xclipse940/scripts/test-nir-device.ps1 -Serial RQCWC05E23D -Binary radv-xclipse940/build-nir-index1-android-20260908-01/sgpu-nir-client -Spirv data/devices/SM-S926B/2026-09-08-three-steps-03-host/ssbo-index1.spv -ReferenceSpirv data/devices/SM-S926B/2026-09-08-three-steps-03-host/add-1.spv -ReportDirectory data/devices/SM-S926B/2026-09-08-three-steps-03 -RemoteDirectory /data/local/tmp/radv_nir_idx1_20260908
& $py -m unittest discover -s radv-xclipse940/tests -p '*evidence.py'
git diff --check
```

Regression runs use the same runner/binary with ssbo-add2.spv plus add-2.spv
reference (report suffix -regression-ssbo), and add-66.spv without ReferenceSpirv
(suffix -regression-push). Inputs and remote directories are in inputs.json.
Encoder boundary command: Zig cc -target x86_64-windows-gnu -std=c11 -Wall
-Wextra -Werror -O2 -I radv-xclipse940/include, sources tests/test_ssbo_program.c
and src/sgpu_program.c; run its resulting test-ssbo-program.exe. All are under
radv-xclipse940; output/log are in the host build/report directories respectively.

## Exact next technical blocker

The port now stops at a proven additional fixed input offset, not generic SSBO
addressing. Next minimal experiment: capture input[2]+1 (one offset change) and
compare its complete program/IB before admitting another encoding. Alternatively
capture input[1]+2 to prove composition of the two independently varied fields.
Neither combination is admitted today. No graphics, WSI, ACO, generic ISA compiler
or descriptor generalization was attempted in this session.
