# Port-policy second round — 19 October 2026

[Implementation and limits](../../../docs/investigations/port-policy-integration-r2-20261019.md).
This validates the current source candidate, separate from the delivered
MM Memory r2 package and from the first-round port-policy artifact.

- [Context before](context-before.json): 180 matches.
- [Context after](context-after.json): 155 matches.
- [Disposition of the 180 fragments](review.json): 155 remain detected,
  15 are replaced and ten leave detector context while their text is preserved.
- [Eight actual-function integration configurations](integration-host.json).
- [Clear/PM4 comparison](policy-host.json) and [platform suite](contract-host.json).
- [Concurrent BO pool](bo-host.json) and [cache/fingerprint suite](cache-host.json).
- [Final Android build identity](build.json): fresh completed build, 874 steps.
- [Nineteen USB native runs](native.json) and [probe logs](native-logs/README.md).

Native comparisons preserve 317 capability rows, 153 queried feature values
and cache UUID. DMA import/readback and default cache writes pass. All six GPU
fault counters remain unchanged. Native user-pointer import, games/FPS and
complete CTS are not claimed. Textual counts do not measure authorship.
