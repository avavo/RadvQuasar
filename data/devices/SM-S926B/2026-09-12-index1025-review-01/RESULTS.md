# New addressing point and NIR integration of observed offsets

## Discovery

Samsung reference1025+1 passed VkWaitForFences and readback13579be0 with zero
mismatches. Compared with1024, exactly one program byte changes at0x1c:
literal DWORD00001000 ->00001004. This is the alternative form discovered in
ten-steps-01, not an e0501004 instruction. All other program bytes, metadata,
descriptor and both IBs are identical. Among14 snapshots, only code and input
data change (seed moves0x1000→0x1004). Full byte comparison in diff-1-2.json;
comparator slots0/1/2 mean1023/1024/1025. Raw capture returns/errno preserved.

Classification: reference execution is hardware observation; complete byte
equality/deltas are offline proof. The literal carrying the effective offset
is strongly correlated. Generic long-offset encoding, register semantics,
limits/masks and other layouts remain unproven. Two points do not justify
arbitrary substitution. Only1025 was added to the existing exact emitter cases.

New generated64KiB program SHA256:
85CB5C2EEAC3BB8783DC04C536E0C8D002328B578FCBA66D6977E5B4CAF97C2A.
Its full contents equal the reference; host export/hash comparison occurred
before first independent1025 submit. No native capture is a runtime input.
Encoding provenance remains capture-derived even with independent C generation.

## Port implementation

The NIR lowering now accepts every observed scalar input index:
0,1,2,4,63,64,1023,1024,1025. Only0 supports +2; others are restricted to +1.
Replaced repeated resource(...,index) branches and nested diagnostic string
selection with a small explicit index list and numeric logging. Retained all
existing resource checks: scalar uint32, stride4, memberoffset0, binding0/set0,
one load/iadd/store, output16, local size1x1x1. No generic addressing range.

Mesa spirv_to_nir, constant folding, algebraic/copy/DCE passes already supply
constant deref indices; no new SPIR-V parsing/layout arithmetic was needed.
nir_lower_explicit_io still requires an adapted resource contract and was NOT
enabled. Struct stride16 from the previous reference remains outside our NIR
lowering. The backend selects the two observed program forms through the existing
emitter/submit API. No new descriptor, register allocation or scheduling code.

## Hardware results

NIR shaders for4/63/64/1023/1024/1025 each ran against the explicit legacy push+1
reference through the same submit API. Eight cases per shader,48 submissions:

| Case, both paths | Input | Output | Changed output words |
| --- | --- | --- | --- |
| normal |13579bdf|13579be0|1|
| different |2468ace0|2468ace1|1|
| wrap |ffffffff|00000000|1|
| no dispatch |13579bdf|cafedead unchanged|0|

All cases passed fence, CS/WAIT raw0 errno0 and guards;36 with memory effect,
12 controls without effect. Before/after hangs/reset/flags/fault counts zero.
Collected logcat contains no matching GPU fault/reset indication; dmesg denied
is preserved, so kernel-log coverage is limited. No failed submit or GPU retry.
Legacy and SSBO programs are semantically compared, not claimed byte-identical.

Logs retain per-attempt context1, handles1/2/3/4, BOlist1, IB VA08000000,
1024 bytes/minimum alignment32; output300080000, program100240000,
descriptor100050000, IP1 instance0 ring1, chunkID1 length_dw8, seqno1/WAIT_CS,
no syncobj, WAIT2s and external40s, cache actions, raw errno and context queries.

## Regression/negative checks

76/76 live host checks: prior61 plus six accepted offsets, six rejected neighbors
and three rejected +2 combinations.135/135 evidence audits pass (132 previous
preserved plus three new audits). C emitter boundaries pass; unknown1026 and
1025+2 reject without modifying destination. Windows/Android client builds and
C tests use -Wall -Wextra -Werror. git diff --check passes.
No new NIR GPU run for old0/1/2 was necessary to establish extended cases; old
host checks passed and historical hardware audits remain intact. Do not label
historical audits as fresh hardware regression.

## Artifacts and reproduction

Fresh directories, from C:/Users/alvaro/Documents/radv:

```powershell
./radv-xclipse940/scripts/build-reference.ps1 -OutputDirectory radv-xclipse940/build-index1025-reference-20260912-01 -SsboRead -AddOne -InputIndex 1025
./radv-xclipse940/scripts/build-nir-client.ps1 -HostOnly -OutputDirectory radv-xclipse940/build-nir-offsets-host-20260912-01
./radv-xclipse940/scripts/build-nir-client.ps1 -MesaBuild radv-xclipse940/deps-nir-20260907/build-android-repro -OutputDirectory radv-xclipse940/build-nir-offsets-android-20260912-01
& C:/Users/alvaro/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe radv-xclipse940/tests/run_nir_host.py --ssbo --ssbo-index1 --ssbo-index2 --folding --algebraic --export-programs --wide-offsets --client radv-xclipse940/build-nir-offsets-host-20260912-01/sgpu-nir-client.exe --shader-tools C:/Users/alvaro/AppData/Local/Android/Sdk/ndk/27.0.12077973/shader-tools/windows-x86_64 --output data/devices/SM-S926B/2026-09-12-offsets-host-01
./radv-xclipse940/scripts/test-nir-device.ps1 -Serial RQCWC05E23D -Binary radv-xclipse940/build-nir-offsets-android-20260912-01/sgpu-nir-client -Spirv data/devices/SM-S926B/2026-09-12-offsets-host-01/offset-1025.spv -ReferenceSpirv data/devices/SM-S926B/2026-09-12-offsets-host-01/add-1.spv -ReportDirectory data/devices/SM-S926B/2026-09-12-nir-offset1025-gpu-01 -RemoteDirectory /data/local/tmp/radv_nir_offset1025_20260912_01
```

Use new paths on rerun. For other offsets replace1025 in shader/report/remote
names, retaining add-1 reference. Exact argv/status/hashes in host command JSON,
device inputs.json/run.json and build manifests. Vendor reference artifacts:
../2026-09-12-index1025-reference-01; all14 snapshots preserved. Exclusive binary
export offset-1025.bin is in offsets-host-01. Remaining exports are unchanged
equivalence fixtures, not automatically extended-offset native dumps.

## Next technical blocker

The port now reaches both observed addressing forms through NIR with verified
memory effects. Still need a nonadjacent long offset to test literal substitution
outside1024/1025, and orthogonal +2 composition before admitting combinations.
The larger integration problem is resource+byte-offset normalization in NIR
without losing descriptor/layout checks; existing Mesa explicit-IO is the right
candidate, not a new SPIR-V frontend. No speculative generic mask was added.
