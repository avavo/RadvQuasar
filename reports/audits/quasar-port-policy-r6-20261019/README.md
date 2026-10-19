# Port-policy sixth round — 19 October 2026

[Implementation, reproduction and limits](../../../docs/investigations/port-policy-runtime-r6-20261019.md).
The source candidate remains separate from the delivered MM Memory r2 ZIP.

- [Before](context-before.json): 28 matches in 21 files; [after](context-after.json): 9 in 7.
- [Disposition](review.json): eight matching lines in redundant state/wrappers, six redundant includes, two comments, two build-namespace lines and one migrated constant. Nine contract/generic matches remain. These counts do not measure authorship.
- [Actual compiler-key bodies](runtime-host.json): 665,600 pairs, all 64 bytes compared, repeated initialization.
- [Identity/IP/layout](identity-host.json), [platform](platform-host.json), [routing](routing-host.json), [integration](integration-host.json), [contract](contract-host.json), [clear/PM4](policy-host.json) and [concurrent options](options-host.json).
- [Fresh build identity](build.json), [four unchanged exports](exports.json), [isolated source delta](source-delta.patch) and [patch identity](patch.json).
- [Twenty-one native controls](native.json) and [28 exact-byte BCn pairs](bcn-pairs.json).
- [Android release](android-release.json): 16 frames per library, alternating zero/one wait semaphore, real native fences and pixel readback; no compositor.
- [Initial release evaluation](android-release-initial-evaluation.json): a Windows ADB CRLF parsing error, corrected against the original successful parent log without repeating its GPU work.
- [79 native logs](native-logs/README.md).

The stripped library is `a89572cedb3c764befbdf47f4915aaeb309c6cc6006760f0093bc4ae83b29bc1`, 18,150,112 bytes.
All six GPU fault counters stay zero. GPU 37–44 C; battery
34.7–36.8 C, recorded without temperature/battery pauses.
BCn CPU-reference outcomes remain 32 PASS / 24 FAIL equally in both libraries.
Existing losses and partial-region alias limits remain. No game/FPS, complete
CTS, concurrent compositor, RAM-pressure measurement or fresh real-NIR validator
run is claimed. ADPF service delivery is not retested by the release control.
