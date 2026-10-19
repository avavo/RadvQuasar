# Port-policy fourth round — 19 October 2026

[Implementation, reproduction and limits](../../../docs/investigations/port-policy-platform-r4-20261019.md).
This source candidate is separate from the delivered MM Memory r2 ZIP.

- [Context before](context-before.json): 102 matches in 33 files.
- [Context after](context-after.json): 52 matches in 27 files, with no new matches.
- [Disposition](review.json): four matching code/data-contract lines replaced,
  13 includes/directives, 21 implementation comments removed and 12 unchanged
  lines outside the matching context. These counts do not measure authorship.
- [Platform actual-body comparisons](platform-host.json), Android/non-Android.
- [Real NIR on Android](nir.json): 4,242 cases with the debug validator.
- [Diagnostics](diagnostics-host.json): nine configurations.
- [Previous routing suite](routing-host.json), [integration matrix](integration-host.json),
  [clear/PM4](policy-host.json) and [platform contract](contract-host.json).
- [Fresh Android build identity](build.json), [unchanged dynamic exports](exports.json).
- [Twenty-one focused native controls](native.json), including raster, DMA and cache UUID.
- [Twenty-eight exact-byte BCn pairs](bcn-pairs.json), with separate CPU quality status.
- [Native logs](native-logs/README.md): 21 controls, 56 paired BCn processes and one CPU NIR run.

All six GPU fault counters remain zero. Existing CPU quality failures are
retained: 32 BCn runs pass and 24 fail identically on both libraries. Matching
bytes does not approve those losses or fix partial-region alias limits.
No game/FPS, full CTS, concurrent compositor or RAM-pressure measurement is
claimed. Raw BCn pixels and full build logs remain local, bound by hashes.
