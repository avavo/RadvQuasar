# Memory pressure and throughput — 16 October 2026

Target: SM-S926B, Xclipse 940, 12 GB physical RAM. The reported RE2 DX12
failure concerns another device with 8 GB. This session does not reproduce
that failure or certify a fix for it.

The [technical report](../../../../docs/investigations/memory-throughput-20261016.md)
describes allocation policy, command-buffer upload-resource release, rejected
performance experiments and the limits of the supplied RAM notes.
The [source profile](../../../../quasar/radv-integration/vendored-mesa-memory-throughput-20261016/README.md)
pins the runtime inputs; the [package](../../../../packages/quasar940-adrenotools/quasar4-memory-throughput-20261016/README.md)
records the resulting library and delivery identity.

Library SHA-256:
`e687d97cc03607523d3764da84ff54c2ed9117c851a608f774d3ff285c85fbe8`.
Baseline v0.4.3: `b8bc4f9a406f7841ee5ba720371ad563c85babc71eb9af9ed4c7ae962a1ca9f9`.
The source manifest pins 13,012 inputs. The tested library is the stripped
output of a fresh serial build.

- [Seeded BCn](public/seeded-regression.json): 558 fixtures per driver, 1,116 passing executions.
- [Standard controls](public/native-results.json): 151 passing native/Wrapper controls.
- [Materials](public/material-comparisons.json): 40 independent CPU-reference pairs.
- [Broader regression](public/broader-native-regression.json): 145 classified cases, 52 raster readbacks identical to v0.4.3.
- [BC1 review](public/bc1-review.json): 116 Samsung pairs, 14 real asset groups compared directly and through the Wrapper, and 32 same-command-buffer cases / 256 draws across two versions.
- [Memory controls](public/memory-pressure.json): the release-reset step returns 2 MiB; bounded texture cycles pass on both versions. This is not a game RSS saving.
- [Final performance](public/paired-performance.json): 105 processes, five trials, 19 distinct cases; automatic DVFS and explicit negative medians.
- [Identical-binary OIT control](public/oit-repeatability.json): 20 additional processes; identical library copies show timing variation, without erasing the primary negative observations.
- [Supplemental upload timings](public/upload-performance.json) and [rejected experiments](public/rejected-performance-experiments.json).
- [RAM report assessment](public/ram-report-review.json): supplied hypotheses and read-only idle metrics; no 8 GB failure reproduction.
- [Alias requests](public/alias-configuration-controls.json) and [lossy encoder quality](public/compressed-carriers.json).
- [Fresh host decoder](public/host-decoder.json) and [platform checks](public/host-platform.json).
- [Retained encoder](public/host-carrier-encoder.json) and [Android queue-policy runner](public/android-platform-unit.json): unchanged-input evidence, not fresh executions.
- [Build identity](public/build.json), [recipe](public/build-recipe.json), [baseline](public/baseline.json), [BCn origin](public/bcn-origin.json) and [textual context audit](public/source-comparison-audit.json).

Raw records were checked before publication. Device paths, app context,
readback images and private game payloads stay local. Required notices and
historical provenance are retained. Optional lossy compressed encoders remain
disabled by default. GPU counters stay unchanged; the thermal pause threshold
is battery 42 C. App settings and launcher driver selection are preserved.

Real-game textures, 8 GB stability, full CTS, physical scanout and ray-tracing
execution remain open. Synthetic native timings do not establish game FPS.

[Delivery receipt](public/delivery.json): `Quasar-v0.4.4-memory-throughput.zip`
was copied to Download and its hash verified. The launcher selection was
preserved. The local source/evidence archive accompanies the package.
