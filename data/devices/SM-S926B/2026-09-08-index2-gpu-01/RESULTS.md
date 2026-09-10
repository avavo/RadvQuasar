# Index2 addressing and upstream passes: hardware validation

## Confirmed this session

1. Previously built Mesa folding/algebraic frontend executed identity-ssbo on
   S926B: ../2026-09-08-upstream-reuse-gpu-01 (eight NIR/legacy cases).
2. Controlled Samsung input[2]+1 reference changed exactly one DWORD relative
   to index1: 0x1c e0500004 -> e0500008. Full capture retained in
   ../2026-09-08-index2-reference-01; this was documented before implementation.
3. Independent emitter and NIR now accept index2+1. Generated 65536 bytes match
   the complete reference program, SHA256
   4B4B750F990FCBA698EB9FC94DAA8A57A0E1A30A59F54292C462D6A55DE0201D.
   The runtime reads SPIR-V, not captured native code. Encoder words are still
   capture-derived; this is independent generation, not independent ISA discovery.

Eight cases passed in each of index2-gpu-01 (direct index2), index2-gpu-03
(index2 computed by Mesa folding) and index2-gpu-04 (push+(32+34), legacy+66).
Both NIR and legacy paths ran each normal/different/wrap/no-dispatch case.
For +1: 13579be0, 2468ace1, 00000000, unchanged cafedead. For +66:
13579c21, 2468ad22, 00000041, unchanged cafedead. All CS/WAIT raw0 errno0,
fence completion, one changed output word (zero for controls), zero bad guards.
Including the initial identity test, 32 independent-backend submissions passed:
24 with memory effects and eight no-dispatch controls. Vendor capture is separate.

## Implementation and limits

No additional Mesa implementation was needed for the new offset: existing
spirv_to_nir/deref constant inspection and the just-integrated upstream folding
pass already represent/evaluate it. Xclipse lowering/emitter only admit the new
observed word, input_index2 and +1. Submit already seeds/guards the selected index
and validates the entire emitted program, so no new submit ABI code was needed.
Reference/client input selectors and C boundary/host/evidence tests were extended.

Observed indices0/1/2 have values0/4/8 in this word. Arbitrary byte-offset encoding
is still a hypothesis. Index3, index1+2, index2+2 and dynamic indices remain
explicitly rejected. No new native ALU instruction, register allocation,
scheduling, graphics or WSI was introduced. Output remains SSBO[16], same BO.

61/61 live host checks, 126/126 evidence audits (123 prior tests preserved),
rebuilt C encoder boundary tests, strict Windows/Android -Wall -Wextra -Werror
builds and git diff --check pass. Seven optimized/direct pairs compare all bytes.
The historic fixture name fold-index2-rejected is preserved but its expected
result becomes success only with --ssbo-index2; older evidence remains unchanged.

## Submission and diagnostics

Full per-attempt logs include context, BO handles/VA, BO list, IB/chunks, IP/ring,
fence/WAIT and raw errno, deadline, readback and before/after context queries.
Index2 path uses context1, BOs1/2/3/4, list1; IB08000000 size1024/alignment32;
output300080000, program100240000, descriptor100050000; IP1 instance0 ring1;
one chunk ID1 length_dw8, seqno1/WAIT_CS (no syncobj), WAIT2s, outer timeout40s.
Before/after hang/reset/flags/fault counts are zero. No GPU fault/reset indication
found in available logcat; broad matches were HYPER-HAL power-hint TIMEOUT and
HoneySpace UI progress timeout fields, not GPU failures. dmesg remains denied.
This limited visibility is not a claim of complete kernel-log coverage.

One local test invocation had a misspelled reference path and exited1 before
device access. index2-gpu-02/RESULTS.md preserves the failure; corrected invocation
used fresh index2-gpu-03. No failed submit or GPU retry occurred.

## Exact reproduction

From C:/Users/alvaro/Documents/radv; all output paths must be fresh on rerun.
Build manifests snapshot sources and commands; host *.command.json and device
inputs.json/run.json preserve arguments, hashes, serial, times and exit statuses.

```powershell
$py='C:/Users/alvaro/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
$shaderTools='C:/Users/alvaro/AppData/Local/Android/Sdk/ndk/27.0.12077973/shader-tools/windows-x86_64'
./radv-xclipse940/scripts/build-nir-client.ps1 -HostOnly -OutputDirectory radv-xclipse940/build-nir-index2-host-20260908-01
./radv-xclipse940/scripts/build-nir-client.ps1 -MesaBuild radv-xclipse940/deps-nir-20260907/build-android-repro -OutputDirectory radv-xclipse940/build-nir-index2-android-20260908-01
& $py radv-xclipse940/tests/run_nir_host.py --ssbo --ssbo-index1 --ssbo-index2 --folding --algebraic --export-programs --client radv-xclipse940/build-nir-index2-host-20260908-01/sgpu-nir-client.exe --shader-tools $shaderTools --output data/devices/SM-S926B/2026-09-08-index2-host-01
./radv-xclipse940/scripts/test-nir-device.ps1 -Serial RQCWC05E23D -Binary radv-xclipse940/build-nir-index2-android-20260908-01/sgpu-nir-client -Spirv data/devices/SM-S926B/2026-09-08-index2-host-01/ssbo-index2.spv -ReferenceSpirv data/devices/SM-S926B/2026-09-08-index2-host-01/add-1.spv -ReportDirectory data/devices/SM-S926B/2026-09-08-index2-gpu-01 -RemoteDirectory /data/local/tmp/radv_idx2_gpu_20260908_01
& $py -m unittest discover -s radv-xclipse940/tests -p '*evidence.py'
git diff --check
```

Computed index run substitutes fold-index2-rejected.spv with the same reference;
fold-literal run uses add-66.spv reference. Exact remote commands in each run.json.

## Next technical gate

Current endpoint: SPIR-V -> Mesa optimization -> bounded input index2 -> own
encoder -> SGPU -> fence/readback. To move toward a rule rather than individual
cases, test a nonadjacent constant index and a field boundary via controlled
reference captures before accepting a range. Also prove composition with +2
separately. Neither arbitrary offset nor independent offset/addend composition
is established by these three points alone.
