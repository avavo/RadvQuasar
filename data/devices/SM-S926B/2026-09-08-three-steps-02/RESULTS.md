# Step 2: independent emission and direct SGPU execution of input[1] + 1

Implemented `sgpu_program_emit_ssbo_add_index`: index 0 retains +1/+2;
index 1 admits only +1. The original API delegates to index 0. Unknown index or
constant combinations return -EINVAL before touching destination or GPU.
Submit request now carries ssbo_input_index, validates the entire program,
seeds/checks the selected input and retains all guards. Non-SSBO requests with
nonzero input index are rejected. SSBO client accepts optional final index.

Generated 64KiB file has SHA256
CAD0F8E2F65D63F9DCBE5CA2EC1CFE3A6FFE98ABA99D961B6DE2DBB2E1D5BE80:
byte-identical to step 1, emitted by C without loading a capture. Encoding words
remain capture-derived; independent generation is not independent ISA discovery.

Observed on S926B, case-0 through case-3 (full commands/returns in matching JSON):

| Case | Input | Output | Changes | Fence / guards |
| --- | --- | --- | --- | --- |
| normal | 13579bdf | 13579be0 | 1 word | pass / 0 bad |
| different | 2468ace0 | 2468ace1 | 1 word | pass / 0 bad |
| uint32 wrap | ffffffff | 00000000 | 1 word | pass / 0 bad |
| no dispatch | 13579bdf | cafedead sentinel | 0 words | pass / 0 bad |

All CS/WAIT raw=0 errno=0; context 1, BO handles 1/2/3/4, BO list 1;
IB VA 08000000 size 1024, required start/size alignment 32, IP1 instance0 ring1;
output 300080000, program 100240000, descriptor 100050000. One chunk ID1,
length_dw8; seqno1/WAIT_CS fence, no syncobj. WAIT bound 2s, outer timeout10s.
Full per-attempt state and pointers remain in logs. Context before/after state,
hang/reset/fault counters are zero. No matching GPU fault/reset indications in
collected logcat. dmesg before/after denied (exit1), so kernel-log absence is NOT
claimed. No retries or simultaneous encoding changes were needed.

Build/replay from repository root, substituting fresh output paths:

```powershell
./radv-xclipse940/scripts/build-submit-client.ps1 -SsboEncoding -OutputDirectory radv-xclipse940/build-index1-encoder-20260908-01
# Push sgpu-ssbo-client to a fresh /data/local/tmp directory, then:
adb -s RQCWC05E23D shell 'timeout 10 /data/local/tmp/radv_idx1_encoder_20260908/sgpu-ssbo-client --run 1 0 1'
# Repeat cases 1, 2, 3 only after prior success; exact commands in case-*.json.
```

NDK build and static analysis passed with -Wall -Wextra -Werror. Next step is
NIR selection of input index 1, with explicit rejection of all unproven cases.
