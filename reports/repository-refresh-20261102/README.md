# Source, build and native evidence — 2 November 2026

The [investigation](../../docs/investigations/repository-refresh-20261102.md)
explains the Mesa import, normal BC6H/BC7 defaults and legacy drain repair.
The [manifest](../../quasar/radv-integration/vendored-mesa-refresh-20261102/source.json)
pins 13,082 inputs at Mesa `a1c054214a4a3fdd260e7925429a0221614f7207`.

- [Builds](public/builds.json): two 885-target fresh Android builds, then an
  incremental command-buffer rebuild/relink; final profile and library hashes.
- [Host checks](public/host.json): 294,912 format comparisons, 72 legacy-drain
  fixtures, 4,981,600 port cases, color/upload adapters and option cache.
- [Native controls](public/device.json): Debug/Perf normal storage and opt-ins,
  14 byte-identical image pairs, Arm ASTC12 references and fault/temperature data.
- [Installed v0.4.9 heap query](public/rdr2-heap-query.json): 2 GiB by default,
  8 GiB without the RE9 cap on the laboratory SM-S926B. The reported RDR2
  failure is on another device; no causal diagnosis or game reproduction.
- [Publication review](public/publication.json): selected synthetic data and
  hashes only; raw app/private logs, host paths, binaries and identifiers omitted.
- [Provenance recheck](../audits/quasar-current-20261102/README.md): retained
  exact-token decisions, independent of GPU correctness.

Final stripped libraries:

| Variant | SHA-256 |
| --- | --- |
| Debug | `d217f0a54de3aa6af0fc45899a64b603f9090015ea926cb6348531ced5af05d4` |
| Perf | `583fd739daaa9ed293779bb930431a440b8a242e20fe5b23dac03868031183c1` |

Normal 4096² single-level requirements are 144 MiB for unsigned BC6H and
80 MiB for BC7. Opt-ins measure 80 MiB for BC6H RGB9E5, 4 MiB for compact
BC7 ASTC8 and 2.25 MiB for compact ASTC12. These are image requirements,
not game RSS. BC4/BC5 sharing remains 8/16 MiB in these RE9 build profiles.
Debug logged memory activity; Perf did not in the same probe.

Both Arm fixtures stay within 1/255, guards remain intact and all six GPU fault
counters stay zero. Recorded GPU temperature rises from 35 to 42 °C; battery
temperature from 32.6 to 33.6 °C. Runners have no battery/thermal pause and
do not change Android controls. They stop synthetic work if a game starts.

Lossy CPU-oracle mismatches remain in the native pattern strings; equality
between Debug/Perf does not make those carriers lossless. There is no game
stability/FPS/stutter claim, complete CTS result, second clean rebuild or
replacement package delivery. Historical package hashes are unchanged.
