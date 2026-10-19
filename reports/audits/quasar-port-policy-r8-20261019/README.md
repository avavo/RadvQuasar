# Port residual review r8 — 19 October 2026

[Implementation and limits](../../../docs/investigations/port-policy-residuals-r8-20261019.md),
[source profile](../../../quasar/radv-integration/vendored-mesa-port-residuals-20261019/source.json).

Two inherited integrations are rewritten: compute local-ID packing and the NGG
streamout option. The first still repeated the reference assignment, despite
the old comparator returning zero; the second retained its predicate structure
with a renamed field. This corrects the interpretation of the earlier zero.

- [Original comparator before](context-before.json) and [after](context-after.json): zero in both.
- [Cross-file scan before](cross-file-before.json) and [after](cross-file-after.json): 215 candidate files / 117 reference files; 14 spans become 12.
- [Manual decisions for every retained span](review.json): standard interfaces, register protocol, Mesa integration context, a generic swizzle tail, and normative EAC constants. These matches remain visible and are not certified as independently authored.
- [Actual assignment comparisons](host.json): 16,800 compute-ID pairs and 16,800 streamout pairs pass, using real AMD enums and prior/current source assignments with dependency stubs.
- [Fresh build](build.json), [sanitized full console](build.log), [ELF header](elf-header.txt), [production diff](source-delta.patch) and [reproduction identities](fixtures.json).

The fresh Android build passes all 877 steps. The stripped AArch64 library is
18,246,632 bytes, SHA-256
`861083950a5e1e6f5153f698150e218b53bcd1df92178c62fe6a9688ca7c71b4`.
Its four public exports match the previous ASTC8 library. All 13,037 pinned
source inputs are verified after building.

ADB returned no devices. This library has **not** been tested on the phone,
and no new ZIP was delivered. Previous device results and delivered packages
retain their original hashes. The source/profile/build results do not establish
game compatibility, FPS, BCn quality improvement or full CTS compliance.

The broader detector preserves identifiers and exact 40-token windows, so
shorter or rewritten code may escape. Some tokens on changed lines are still
upstream context. Neither the scan nor this behavioral rewrite certifies
zero Jim ancestry, exclusive authorship or clean-room provenance. Lee Gao's
ASTC packer and Mesa/Intel tables keep their original attribution; notices and
history are preserved.
