# Carry SSBO 63/64: reference and independent execution

Continues the conclusions of ../2026-09-08-addressing-review-01/RESULTS.md.
No generic addressing rule was enabled. Only the two captured +1 forms were
added to the direct encoder/client and reference selector. NIR remains0/1/2.

## Findings, classified

**A, hardware:** Samsung references at indices63 and64 both return13579be0 for
input13579bdf, VkWaitForFences success, zero mismatches. Independently generated
programs then passed four cases each via SGPU: inputs13579bdf/2468ace0/ffffffff
produce13579be0/2468ace1/00000000; no-dispatch preservescafedead. Eight CS/WAIT
successes, fences completed, six one-word effects and two zero-effect controls,
zero bad guards. Full logs in ../2026-09-09-index{63,64}-encoder-01/case-*.log.

**B, offline:** comparison of ALL14 BOs against index2 and between63/64:
only program DWORD0x1c and the CPU-seeded data words change. Both IBs, all VA/map
identities, descriptor262144 bytes and metadata are identical. Program64KiB:

| Index | DWORD0x1c | SHA256, captured and generated |
| --- | --- | --- |
| 63 | e05000fc | C1C0DEB942BFA574EB1007BDCDA90DE3528AF7D81B609D3549BF3F00B3A59930 |
| 64 | e0500100 | 6D3368B07BB77AA29F42D38613A0EF9603FDC522EF136CC26863B0DA6157234E |

63→64 changes two program bytes (0x1c and0x1d), one DWORD. Input moves from
byte0xfc to0x100. diff-*.json preserves every changed byte/DWORD; manifest files
preserve all hashes. In this comparator invocation dataset slots0/1/2 mean
indices2/63/64, respectively, not shader indices0/1/2. Manifest source paths
remove ambiguity. Generated files were emitted with exclusive creation on device,
then pulled; emitter does not read a native capture at runtime.

**C, strong correlation:** the same observed word carries the transition from
semantic byte offset0xfc to0x100; no observed format/size/metadata/IB change.
Simple 8-bit truncation in this fixed form is refuted by correct index64 readback.
The changed byte at0x1d is required by the observed representation, not ignored
low-byte wrap to input0 (which remains sentinel).

**D, still unknown:** exact contiguous width, mask, sign, stride semantics,
reserved bits and upper-format transitions. A contiguous unsigned byte-offset
model would need at least9 bits, but a shifted DWORD index remains observationally
equivalent. This does NOT prove a16-bit field or all intermediate offsets.
No generic interval, +2 composition or ISA opcode name is claimed. Encoding
constants remain capture-derived, though code generation is independent.

## Implementation and checks

sgpu_program_emit_ssbo_add_index accepts exact indices0/1/2/63/64 (+2 only at0).
Direct client selector admits63/64. Submit reuses its existing program validation,
input-index seeding and guard checks; no new ABI or convention. Unknown neighbors
62/65 and63/64+2 are rejected without modifying destination. C boundary suite
passes, including existing0/1/2 cases and trailing guard. NDK strict build and
static analysis passed; host boundary binary built with -Wall -Wextra -Werror.
All126 prior evidence audits pass. git diff --check passes. NIR was not modified
or claimed to support63/64, and no new NIR GPU regression was run in this turn.

Per submit: context1, BO handles1/2/3/4, BO list1; IB08000000,1024 bytes,
required alignment32; output300080000, program100240000, descriptor100050000;
IP1 instance0 ring1, one ID1 chunk length_dw8, seqno1/WAIT_CS, no syncobj.
WAIT bound2s, external timeout10s (vendor20s). Logs preserve errno/raw returns,
all VAs/IB words, before/after state, caches and memory effects. Context
hang/reset/flags/fault counters remained zero. No fault/reset indication found in
accessible logcat; regex matches were UI progress and echoed adb timeout commands.
dmesg denied (exit1) is preserved; absence of kernel faults is not fully observable.
No submit failure or retry occurred.

## Reproduction and artifacts

From repository root, choose fresh build/report/remote paths:

```powershell
./radv-xclipse940/scripts/build-reference.ps1 -OutputDirectory radv-xclipse940/build-index63-reference-20260909-01 -SsboRead -AddOne -InputIndex 63
./radv-xclipse940/scripts/build-reference.ps1 -OutputDirectory radv-xclipse940/build-index64-reference-20260909-01 -SsboRead -AddOne -InputIndex 64
./radv-xclipse940/scripts/build-submit-client.ps1 -SsboEncoding -OutputDirectory radv-xclipse940/build-carry-encoder-20260909-01
```

Reference directories index63-reference-01/index64-reference-01 contain original
reference.json command/timestamps/exit/log hash, source build artifacts and14
captured BOs each. Direct commands in encoder case-*.json have the form:
`timeout 10 /data/local/tmp/radv_carry_encoder_20260909_01/sgpu-ssbo-client --run 1 CASE INDEX`,
CASE0..3 and INDEX63/64. Binary is pushed from the strict build above.
emit.json records exclusive generated-file commands; generated.bin remains local.

Comparison reproduction (Python runtime used throughout this project):

```powershell
& C:/Users/alvaro/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe radv-xclipse940/tools/review-ssbo-addressing.py --folders 2026-09-08-index2-reference-01 2026-09-09-index63-reference-01 2026-09-09-index64-reference-01 --output data/devices/SM-S926B/NOVO-CARRY-REVIEW
```

## Next most informative experiment

Width gate8bits is resolved for these forms. Continue the review's orthogonal
layout experiment (same scalar32 load, changed array stride) to distinguish
semantic byte displacement from fixed element indexing. For another width gate,
1023/1024 stays within64KiB and tests0xffc→0x1000; neither is currently supported.
Do not jump to a general mask or use arithmetic-push literal thresholds as SSBO
offset limits. NIR exposure of63/64 can follow, but cannot resolve field semantics.
