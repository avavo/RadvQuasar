# Port-policy seventh round — 19 October 2026

[Implementation and limits](../../../docs/investigations/port-policy-schema-r7-20261019.md).
The candidate is separate from the delivered MM Memory r2 ZIP.

[Expanded validation of this exact binary](../quasar-port-policy-r7-expanded-20261019/README.md):
88 additional BCn pairs, descriptor/reset and synchronization controls, and actual
r6/r7 pipeline-cache interchange. The expanded report retains its CPU quality
failures and two default-policy SKIPs separately.

- [Before](context-before.json): nine matches in seven files. [After](context-after.json): zero.
- [All nine decisions](review.json): schema, namespace, metadata, two dispatchers and generated canonical exports. Zero context overlap is not an authorship/clean-room certificate.
- [Host actual-type/body comparisons](schema-host.json): compiler/hardware/NIR bytes, meta keys, decoration/stage outcomes and exact color-register traces.
- [Fresh build](build.json), [four identical exports](exports.json), [isolated patch](source-delta.patch) and [patch identity](patch.json).
- [21 native controls](native.json), [28 exact-byte BCn pairs](bcn-pairs.json), [32 Android-release frames](android-release.json).
- [Actual Android CPU schema, 4242 real NIR cases and real SPIR-V parser](cpu-nir-spirv.json): two valid decodes/three expected stage rejections; one negative-fixture ID correction disclosed.
- [Reproduction fixtures](fixtures.json), [82 logs](native-logs/README.md).

Library SHA-256: `0e7a4a588ea4e529757921683806e52bca55876fb43b16055746e69ce1bb0a0b`, 18,150,168 bytes.
All six GPU counters remain zero. GPU 50–56 C; battery
42.2–43.9 C, recorded without temperature/battery stops.
BCn retains 32 CPU PASS and 24 FAIL equally in both versions. Existing encoder
losses and partial-region alias limits remain. No game/FPS, RAM-pressure,
complete CTS, concurrent compositor or ADPF-service validation is claimed.
