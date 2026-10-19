# Port-policy third round — 19 October 2026

[Implementation, reproduction and limits](../../../docs/investigations/port-policy-routing-r3-20261019.md).
This source candidate remains separate from the delivered MM Memory r2 ZIP.

- [Context before](context-before.json): 155 matches in 40 files.
- [Context after](context-after.json): 102 matches in 33 files.
- [Disposition](review.json): canonical-header deduplication, unused dependencies,
  changed implementation and context-only changes recorded separately.
- [Actual routing comparisons and sync-header forwarding](routing-host.json).
- [Existing integration matrix](integration-host.json),
  [clear/PM4](policy-host.json) and [platform suite](contract-host.json).
- [Fresh Android build identity](build.json).
- [Twenty-one native controls](native.json), including GS/raster and cache UUID.
- [Twenty-eight exact-byte BCn pairs](bcn-pairs.json), with separate CPU quality status.
- [Native logs](native-logs/README.md): 21 controls plus 56 paired BCn runs.

All six GPU fault counters stay at zero. Existing CPU quality failures are
retained: 32 runs pass and 24 fail identically on both libraries. Matching bytes
does not approve those quality failures. No game/FPS, full CTS or RAM-pressure
measurement. Raw pixels and full build logs remain local, bound by hashes.
