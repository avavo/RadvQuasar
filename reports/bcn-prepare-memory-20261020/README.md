# BCn preparation memory evidence

The one-file production change removes duplicate cold compilation of internal
BCn conversion pipelines across recording threads. It is not a demonstrated
fix for the reported game exits.

- `parallel-parent.json`, `parallel-fixed.json`: thirteen pairs, identical
  options and returned raw block hashes, process HWM and sampled fault counters.
- `raw-copy-device.json`: initial nine-process upload/copy/memory series.
- `sampled-device.json`: nine-process series adding native carrier sampling.
- `fixed-inflight.json`: sampling and lifetime regression on the final driver.
- `cache-validation.json`: five unchanged cache identity pairs; no GPU submits.
- `build-validation.json`: AArch64 ELF exports, driver hashes and all 34
  unchanged embedded SPIR-V payloads.
- `summary.json`: machine-readable scope, comparisons and evidence hashes.
- Frozen `*-probe-source.c`: exact initial probe source bytes matching the
  hashes in the corresponding evidence; current shared helpers are named in
  those records. Build with `-Iquasar/tools` when compiling these snapshots.

Current probe sources and a reproducible compiler helper are in `quasar/tools`,
`quasar/tests/graphics/scenes/bcn-inflight-sample.comp` and
`quasar/scripts/build-bcn-memory-probes.ps1`.

MiB is 1,048,576 bytes. Process RSS/HWM, GPU allocation accounting and system
available memory are different measurements. Guard/readback success is not a
full texture-quality or CTS result. No game logs were collected.

See [the investigation](../../docs/investigations/bcn-prepare-memory-20261020.md)
for the tradeoff in first preparation of distinct formats and test limits.
