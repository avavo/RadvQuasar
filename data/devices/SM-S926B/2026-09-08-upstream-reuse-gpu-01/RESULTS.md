# Mesa pass reuse validated on S926B

The unchanged build-nir-reuse-android-20260908-01 binary executed identity-ssbo.spv
against explicit legacy add-1.spv. All eight cases passed: both paths return
13579be0, 2468ace1, 00000000, and unchanged cafedead for no-dispatch.
CS/WAIT success, fences, guards and context checks passed. Raw/canonical NIR,
per-submit context/BO/VA/IB/chunk/seqno/errno and memory effects are in run.log;
inputs.json and run.json preserve hashes and exact reproduction command.
No GPU fault/reset indication found in collected logcat. dmesg is denied, so
kernel-log visibility remains limited. This closes the prior frontend GPU gate
for the tested identity SSBO form, not all possible NIR optimizations.

Next action: controlled reference input[2]+1, without changing independent code
until capture comparison. See ../2026-09-08-index2-reference-01/RESULTS.md.
