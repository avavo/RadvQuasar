# BC7 option memory comparison — 20 October 2026

Structured synthetic results only. No game logs, logcat, bugreports or dumps
were collected. Game crash resolution, long game sessions and 8 GB devices
remain unverified.

Candidate library: `1ec21e2658fd0e6882c6bd5b3377bd30f781f1c6be164e271caa4d33e5037f37`.

- `build.json`: 13,045 pinned inputs, two production changes, unchanged 34
  embedded texture shaders, four exports. Incremental 121-step rebuild after
  an 877-step Android build; rejected POPS edits were restored first.
- `host.json`: 24,576 actual-selector cases; 96 intended differences.
- `device.json`: 54 native processes, 17 byte-identical sampled-image pairs,
  eight allocation and eight cache queries, two lifetime and two streaming
  controls. Thirty CPU quality FAIL results remain equally on both sides;
  paired equality is not an exact-quality certification.
- `baseline-*.json`: supplied archives compared before the policy change.
  The first streaming probe sampled memory before submissions, so its
  `gpu_live_peak` is not a measured peak during conversion. The final probe
  samples before and after completion and names it `gpu_live_sampled_peak`.
- `post-interlock-health.json`: original driver health control after the
  rejected interlock test. Four empty queue submissions passed without new
  fault-counter changes.
- `publication.json`: source and published-record hashes. Per-pattern
  temporary-directory paths were removed from the published environment;
  the runner and synthetic-output hashes remain recorded.

The final candidate validation kept GPU fault counters at 141/101/40/0/0/0;
these are inherited nonzero totals, not a claim of zero historical faults.
GPU temperature was 34–49 °C, with no thermal or battery cutoff.

See [investigation](../../docs/investigations/bc7-memory-preference-20261020.md),
[extension limits](../../docs/investigations/extension-contract-review-20261020.md)
and [BC6H HDR investigation](../../docs/investigations/bc6h-astc-hdr-r2-20261020.md).
