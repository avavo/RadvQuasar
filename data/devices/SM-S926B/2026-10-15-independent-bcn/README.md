# Independent BCn controller regression

Session started 2026-10-15; release documentation completed 2026-10-16.
Target: Galaxy S24+ / SM-S926B, Xclipse 940. Candidate library SHA-256:
`2d430bd503ba9bf63779f27fd452f2b864d799f43e9ff59887b41ee83390f490`.

| Validation | Result and scope |
| --- | --- |
| Seeded BCn | 558 cases per driver, 1,116 paired executions against the actual v0.3.1 phone library; all pass the unchanged CPU oracle and readback guards. |
| Standard native battery | 120 BCn cases, 18 Wrapper image-copy cases, 13 general controls: 151 passes. |
| Wider native battery | 145 cases: 82 PASS, 53 EXECUTED, five capability queries, five unsupported scenes skipped. EXECUTED alone is not an independent pixel pass. |
| Paired raster scenes | All 52 executed scene readbacks match v0.3.1; five scenes are skipped on both. |
| Materials | 40 CPU-reference pairs / 80 renders, tolerance one component level, all pass. |
| Alias configuration controls | 25 pairs / 50 renders, requested alias flags on/off produce identical images. Actual alias selection was not independently instrumented. |
| RGB / PVRTC | RGB family and host-copy controls pass, including 74 and 146 internal checks; all four independent PVRTC fixture groups pass. |
| Host decoder | 300,000 BPTC blocks and 131,072 RGTC endpoint pairs pass. |
| Host compressed encoder | 4,096 blocks plus constant-block controls complete; quality remains lossy. |
| Fresh build | Compiles from pinned vendored source; all stripped ELF sections match the tested library except the GNU build identifier. |

GPU fault counters remain unchanged. The final regression uses the battery
pause threshold of 42 C, with no forced clocks. The older comparison recorded a
user-requested thermal override separately. No Faux operation or modification
was performed. Games, full CTS, ray-tracing execution, and physical scanout are
not validated by these records.

## What changed

The local controller and compressed encoders replace the legacy BCn controller,
shader, precomputed EAC fitting table, and CPU timing header. Exact storage is
the default. The integration also repairs RGB copy routing/format selection and
the buffer-to-PVRTC upload route found broken in v0.4.1.

The optional lossy encoders do not satisfy the strict original BCn pixel oracle.
BC4 passthrough retains its maximum two-level difference. In this corpus,
BC5/BC4-SNORM/BC5-SNORM and BC7 show larger worst-case errors than the previous
experimental encoders, despite fewer differing BC7 pixels. They remain off by
default and are not claimed as quality-equivalent replacements. Their limits
are explicit in [the investigation](../../../../docs/investigations/independent-bcn-regression-20261016.md).

## Evidence

The [public JSON records](public/) distinguish the actual baseline, the earlier
v0.4.1 comparison, and the final candidate. Each derivative retains original
record/log hashes. Private device paths, APK locations, serial numbers, raw
images, and local usernames are excluded. Synthetic fixtures are reproducible
from the published runner and seed manifest; raw images stay local.

The preliminary 1,116-run experiment on an earlier candidate had a log-harvest
CRLF issue and is not counted as the final battery. The final complete run has
individual records, logs, driver/probe/fixture identities, guards, clocks, and
battery observations verified by the publication and package tools.

[Source profile](../../../../quasar/radv-integration/vendored-mesa-independent-bcn-20261015/README.md)
· [Current status](../../../../docs/status/STATUS.md)
