# Stride experiment completed

Observed on S926B: uint words[4] (stride4) and Slot{uint value;uint pad[3];}
slots[1].value (stride16) load byte16 and store byte64. SPIR-V layouts differ,
validated/disassembled by upstream tools. CPU seed remains DWORD4; output guard
remains DWORD16, not logical slot indices. Both vendor references pass fence,
readback13579be0 and zero mismatches.

All14 BO snapshots (1,576,960 bytes), descriptor, metadata and both IBs are
byte-identical between layouts. Program DWORD0x1c=e0500010. Independent C emitter
now supports this exact input4+1 form; full generated64KiB matches capture SHA256
3C0792C4F66EE87D950E831DD175A066DDA9FF052EA1BD767370DAE7E59820CD.
Four direct cases passed:13579be0,2468ace1,00000000 wrap,cafedead no-dispatch.
CS/WAIT raw0 errno0, fence, guards and context before/after checks passed.
Context1, four BOs/list1, IB08000000/1024bytes/alignment32, program100240000,
output300080000, descriptor100050000, IP1/instance0/ring1, chunk1/8DWORDs,
seqno1 WAIT2s, external10s. Full parameters/errors in encoder case-*.log/json.
No fault/reset indication in available logs; dmesg denied limits visibility.

Conclusion: logical array index alone is not what this compiler emits. Layout
is resolved into an equivalent access representation before native emission.
Byte displacement versus shifted scalar-word index is still not separated;
do not claim generic ISA width, layouts or offsets. NIR backend remains0/1/2:
the structure case was compiled by Samsung, not newly supported in our NIR.
No speculative Mesa lowering or generic range was enabled.

Reproduction: build-reference.ps1 -SsboRead -AddOne -InputIndex4, with and without
-SlotStride16 (PowerShell argument is `-InputIndex 4`). Builds reside at
build-stride{4,16}-reference-20260912-01. Direct strict build:
build-submit-client.ps1 -SsboEncoding -OutputDirectory radv-xclipse940/build-stride-encoder-20260912-01.
Scripts under radv-xclipse940/scripts; choose fresh paths. Exact capture/submit
commands and hashes remain in ../2026-09-12-stride{4,16}-reference-01 and
../2026-09-12-stride-encoder-01. Comparator slots0/1/2 mean oldindex2/stride4/stride16.
Boundary tests and all129 evidence audits pass; strict builds and diff check pass.
Next field-width experiment:1023/1024, semantic offsets0xffc/0x1000, within64KiB.
