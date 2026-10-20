# Rejected POPS experiment — 20 October 2026

`interlock-device.json` contains structured results only, without raw game or
system logs. The final coherent shader uses an explicit fragment-write to
host-read barrier and a finite fence. The baseline fails ordered increments.
The candidate returns zero counts and increments GPU hang/timeout counters
from 140/39 to 141/40; no further candidate submissions were made.

The driver experiment was rejected. `rejected-pops.patch` preserves the four
ACO edits. `rejected-pops-cache.patch` preserves its opt-in cache-domain tag;
its reconstructed physical-device source matches the failed profile's hash.
Both deltas apply to the ASTC optimized source before the memory-preference
change. They are evidence, not patches recommended for use.

The candidate binary tested here had SHA-256
`01e7d3e1295aff5c3bc5acd5262dc69f826e49ae65d81433ccc3686678e1f58f`.
The baseline was the previously verified
`be9474f98cf080e0bfdc4b9dc2e134dfbf9e9df5d18168c304b9960869a1de7a`.

The ACO changes and cache tag were removed before the delivered driver build.
The original-driver empty-submit health check then passed, and the final
memory-preference candidate passed its separate validation without another
counter increase. Neither result establishes working interlock.

See [extension review](../../../docs/investigations/extension-contract-review-20261020.md).
