# Port milestones

The [current status](STATUS.md) describes the active release and its limits.
This timeline records milestones rather than cumulative support guarantees.

| Date | Milestone and scope |
| --- | --- |
| 2026-10-16 | v0.4.4 delivered: physical-memory policy, command-buffer upload release and BC4/BC5 parallelism; cache ABI v12. Expanded BC1 comparisons pass, including real ATOS assets and same-command-buffer streaming. RE2 on 8 GB and game material defects remain open. |
| 2026-10-16 | v0.4.3 delivered: local platform/BCn integration routines, command-buffer allocation repair, address32 validation, cache ABI v11. 1,116 seeded executions and 151 native controls pass; 52 raster readbacks match v0.4.2. Historical provenance and shared bindings remain. |
| 2026-10-16 | v0.4.2 delivered: local BCn controller/carriers, RGB/PVRTC repairs, 558 candidate seeded cases and wider native regression. Lossy modes stay disabled and games remain open. |
| 2026-10-15 | Mesa 26.3.0-devel source vendored in the repository; v0.4.1 delivers Quasar exact BC4–BC7 kernels/controller and hash-bound native evidence. Expanded comparisons and regression results are preserved in the successor release. |
| 2026-10-14 | Integrated GPU classification, four queues, Samsung protected memory, optional feature work, and BCn exports. Provenance audits corrected an earlier overly broad removal claim. |
| 2026-10-12 | Additional format and extension coverage, with dated device evidence. |
| 2026-10-11 | MAGELLAN profile consolidation, ACO concurrency and shared memory-budget policies. |
| 2026-10-10 | RE2 texture/material investigation; defects also observed with an uncompressed fallback. |
| 2026-10-09 | DX11 startup format-query fix; Android out-of-memory behavior observed in older runs. |
| 2026-10-06 | ICD and loader extension coverage measured for the profiles of that date. |
| 2026-10-03 | Cuphead tested through the loader under the then-current profile. |

[Investigations](../docs/investigations/README.md), [versions](VERSIONS.md), and
[archived bring-up documentation](../archive/documentation/README.md) retain the
relevant context. A historical probe PASS does not certify the current binary.
