# Platform integration successor validation

Target: Galaxy S24+ SM-S926B, Samsung Xclipse 940. The candidate reimplements
the BCn and platform integration described in the
[technical report](../../../../docs/investigations/port-contract-regression-20261016.md).
Mesa remains at `3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf`; cache ABI is v11.

Candidate library SHA-256:
`b8bc4f9a406f7841ee5ba720371ad563c85babc71eb9af9ed4c7ae962a1ca9f9`.
Baseline: published v0.4.2,
`2d430bd503ba9bf63779f27fd452f2b864d799f43e9ff59887b41ee83390f490`.
The tested candidate is the stripped output of the fresh build.

Validation completed: 1,116 seeded executions and 151 standard native controls
pass; 40 material pairs pass. The broader suite contains 82 PASS, 53 EXECUTED,
five QUERY_ONLY and five SKIP results. All 52 executed raster scene readbacks
match v0.4.2, and 25 requested alias-configuration pairs are equal. GPU fault
counters stay unchanged. Public records below are checked against their raw
results and library identities.

- [Seeded BCn regression](public/seeded-regression.json): 558 fixtures on each driver, original CPU oracle thresholds and readback guards.
- [Standard native controls](public/native-results.json): BCn, loader copies and general rendering/compute controls.
- [Broader regression](public/broader-native-regression.json): native resources and paired scene readbacks against v0.4.2.
- [Material comparisons](public/material-comparisons.json): same shader with compressed input and an independent CPU-decoded control.
- [Upload timings](public/upload-performance.json): three pairs per format, automatic clock scaling; no game FPS conclusion.
- [Compressed quality diagnostics](public/compressed-carriers.json): optional lossy modes, original thresholds unchanged.
- [Alias configuration controls](public/alias-configuration-controls.json): requested flags on/off; actual surface sharing is not independently instrumented.
- [Host platform checks](public/host-platform.json) and [Android queue-policy unit runner](public/android-platform-unit.json).
- [Retained encoder host checks](public/host-carrier-encoder.json): unchanged implementation inputs verified again; not a fresh decoder/encoder host run.
- [Source context comparison](public/source-comparison-audit.json) and [reviewed fragment forms](public/context-review.json): matching is not exclusive authorship.
- [Source/build identity](public/build.json), [decoder provenance](public/bcn-origin.json) and [baseline identity](public/baseline.json).
- [Build recipe](public/build-recipe.json), including the host-memory limitation and successful serial build.
- [Delivery receipt](public/delivery.json): ZIP copied to Download and verified; launcher selection preserved.

The 42 C gate concerns battery temperature. GPU sensor temperature is recorded
separately. No clocks or thermal settings are forced. The Faux application and
launcher driver selection are not operated or changed by this suite. Required
notices and historical provenance remain.

Full CTS, games, physical display scanout and ray-tracing execution are outside
this validation. Capability queries and successful pipeline creation are not
execution certificates. Raw laboratory paths, captures and device identifiers
remain local; public derivatives retain hashes.
