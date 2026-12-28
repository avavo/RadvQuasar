# Port milestones

The [current status](STATUS.md) describes the active release and its limits.
This timeline records milestones rather than cumulative support guarantees.

| Date | Milestone and scope |
| --- | --- |
| 2026-12-28 | v0.5.8 re-enables Xclipse 940 live Android Vulkan memory-budget reporting and the existing large-BO admission guard by default after the v0.5.7 S24+ RE3 session reached 4.07 GiB process PSS and 2.52 GiB graphics tracking. A limited v0.5.8 menu session remained at a similar footprint, so no reduction is claimed. [Validation matrix](../releases/0.5.8-validation.md). |
| 2026-12-27 | v0.5.7 restores the compact BC7 carrier as the Xclipse 940 default and leaves exact decoded storage opt-in. PGO is reused, not retrained. Hardware validation is pending. [Validation matrix](../releases/0.5.7-validation.md). |
| 2026-12-27 | v0.5.6 adds GFX10.3 auto-index state reuse, source-matched 940 PGO training and five-round command-recording comparisons. Android PGO/no-PGO ThinLTO packages passed exact-package 940 probes; glibc built and passed package checks in CI. Linux hardware and other-GPU validation remain pending. [Validation matrix](../releases/0.5.6-validation.md). |
| 2026-12-27 | v0.5.5 adds graphics-stream task and mesh execution, dual BC6H signedness carriers, multi-plane Android imports and a fresh 940 PGO profile. Targeted 940 Android probes passed. [Validation matrix](../releases/0.5.5-validation.md). |
| 2026-12-26 | v0.5.0 refreshes Mesa to `83f308a58e9c16c5730690944be77f639149bb1d`, integrates the R3/R12-informed Xclipse policies and passes Android ARM64 and host checks. Device validation remains pending. [Review](../investigations/quasar-050-xclipse-r3.md). |
| 2026-12-13 | v0.4.9N: ADPF duration reporting and initial thread scan moved off the presentation path. Android arm64 ThinLTO build/ZIP checks pass; device latency, games and RDR2 are not tested. v0.4.9M capability probes pass DXVK/VKD3D minimum gates on Quasar RADV. [Current status](STATUS.md), [N build record](../../quasar/radv-integration/vendored-mesa-v049n/build-validation.json), [device probes](../../data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md). |
| 2026-12-12 | v0.4.9K adds BO-residency and queue-dependency lifetime fixes after the RDR2 watchdog logs. Focused probes pass, but RDR2 was not tested on K. BC7 ASTC12 is removed from the RAM default before the M profile; the color correction is not game-confirmed. [RDR2 comparison](../investigations/rdr2-reinicio-jim-20261212.md). |
| 2026-11-02 | [Mesa refresh and normal BC6/7 defaults](../investigations/repository-refresh-20261102.md); ASTC/RGB9E5 remain opt-in. Legacy per-draw override restored; new RDR2 memory regression remains under investigation. |
| 2026-10-30 | [Mesa 27 refresh](../investigations/mesa-refresh-20261030.md), RE9 Debug/Perf build variants and removal of an unused overlapping ASTC helper. Native correctness controls pass; game/FPS validation remains open. |
| 2026-10-19 | v0.4.6 MM Memory r2: BC storage alias activation, BC5 ASTC 3D and focused carrier round trip. [Review](../investigations/mm-memory-r2-review-20261019.md) records partial-copy/evaluator limits and no game validation on this exact binary; [configuration](../bcn-configuration.md) lists defaults and dependencies. |
| 2026-10-17–18 | v0.4.5/R4: completed BC4–BC7 rounds, VM/frontface work and RE4 automatic configuration; [checkpoint](../investigations/quasar-045-re4-checkpoint-20261018.md) preserves package-specific evidence and open game issues. |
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

[Investigations](../investigations/README.md), [versions](VERSIONS.md), and
[archived bring-up documentation](../../archive/documentation/README.md) retain the
relevant context. A historical probe PASS does not certify the current binary.
