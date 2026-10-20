# BC7 default policy — 2026-10-20

[Implementation, defaults and limits](../../docs/investigations/bc7-default-20261020.md).
The requested default is BC3 with eligible shared storage. Explicit ASTC8 wins
and disables BC7 alias, including conflicting explicit options.

- `host.json`: 24,576 actual selector cases, including 1,024 ASTC8 cases.
- `device.json`: exact driver/probe hashes, seven allocation policies and
  cache queries, five guarded sampled lifetime cases, marker APIs and HDR
  prototype compute. The raw environment is part of the existing cache key,
  so equivalent selections need not have the same UUID.
- `build.json`, `build-options.txt`, `elf-header.txt`: regenerated existing
  Android dependency build, four expected exports and 34 unchanged embedded
  shaders. Source identity is the new 13,063-input profile, not the stale
  source record in the reused experimental build directory.

The sampling cases cover 432 textures / 5,760 subresources / 46,080 RGBA
samples. Repeated-input readback and allocation release pass; this is not an
absolute BC7 quality oracle. Fault counters are unchanged, GPU temperature
50–63 °C. No battery or temperature cutoff was used.

The runner's first query-only attempt assumed equivalent environment settings
must share UUIDs. That assertion was wrong: the existing environment fingerprint
distinguishes raw settings. The final runner checks the intentional old/new
policy separation and storage results without imposing that false invariant.
No production cache change was needed for this test correction.

No games, game logs or 8 GB device were tested. Game exits remain unresolved.
Interlock/pageable are not newly enabled; native ASTC HDR sampling remains
unvalidated. Existing alias/raw-block and lossy-quality limits remain.
