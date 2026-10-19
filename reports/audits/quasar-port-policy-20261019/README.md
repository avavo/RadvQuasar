# Quasar port-policy review — 19 October 2026

[Implementation, scope and reproduction](../../../docs/investigations/port-policy-reimplementation-20261019.md).
This is a source/host/build/native review of the current candidate, separate
from the delivered MM Memory r2 package.

- [Before](context-before.json): 190 contextual matches in 42 files.
- [After](context-after.json): 180 contextual matches in 40 files.
- [Complete disposition](review.json): every baseline fragment, preserved
  interfaces/notices, replaced policies and the additional linear-clear work.
- [Host function/packet comparison](policy-host.json).
- [Existing platform-policy suite](contract-host.json).
- [Fresh Android build and library identity](build.json).
- [Nine USB native controls](native.json): parent/candidate linear clear,
  frontface, shared-array compute and image memory, plus candidate clear with
  the optimization disabled. All 11 clear cases execute in each clear run.
- [Native probe logs](native-logs/README.md), bound by SHA-256 in the report.

Host baseline/candidate bodies execute with dependency stubs. Native controls
load the exact built library on SM-S926B, with unchanged GPU fault counters.
No game/FPS result, exclusive-authorship percentage or clean-room origin is
claimed. Generated C harnesses, executables and full build logs remain local.
