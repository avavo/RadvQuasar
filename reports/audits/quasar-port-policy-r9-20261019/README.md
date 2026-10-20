# Port contract review r9 — 19 October 2026

[Implementation and limits](../../../docs/investigations/port-contract-r9-20261019.md),
[source profile](../../../quasar/radv-integration/vendored-mesa-port-contract-r9-20261019/source.json).

The PM4 preamble remap block still followed the reference with renamed symbols.
It now uses Quasar opcode/window routing. Eleven geometry decisions share one
local generation contract; the DCC-MSAA gate consumes the local capability
policy, and two unused revision macros are removed. Attribution is preserved.

- [Actual PM4/NGG/DCC host comparisons](host.json): 1,049,040 PM4, 3,932,160 NGG and 400 DCC pairs pass.
- [Repeated r8 controls](r8-controls.json): another 33,600 compute-ID/streamout pairs pass.
- [Fixture history](fixture-history.json): initial signed-enum and mesh-stage-count errors are recorded separately from the final valid run. The real mesh-stage count and static assertion are used in the final fixture.
- [Original context before](context-before.json) / [after](context-after.json): zero under the same comparator.
- [Cross-file before](cross-file-before.json) / [after](cross-file-after.json): 12 to ten grouped windows, unchanged detector and thresholds.
- [Short-line before](short-before.json) / [after](short-after.json): 45 to 42 lines, including two removed unused macros and the replaced DCC gate.
- [Manual disposition of every retained finding](review.json): ten windows and 42 lines remain visible, including standard interfaces, hardware bindings, common executable scaffolding, EAC constants and GLSL attributes. No exclusive-authorship claim is made for them.
- [Fresh Android build](build.json), [sanitized full console](build.log), [ELF header](elf-header.txt), [production diff](source-delta.patch) and [fixture/source identities](fixtures.json).

The fresh build passes all **877 steps**, with **13,038 pinned inputs** verified
afterward. The stripped ELF64 AArch64 library is **18,246,520 bytes**, SHA-256
`87bde1d083340ccba60cf6bb7f3a4efe855e43bc7e605d0e9017677637721e62`.
Its four public exports match the r8 library.

ADB was empty before and after building. The new library has **no device/GPU
validation**, and no new ZIP is delivered. Existing packages and their native
results keep their original identities. No game/FPS, memory saving, BCn quality
improvement or CTS result is claimed for this change.

The PM4 structure was found by manual context review; renamed code can escape
the lexical detectors. Neither the inventories nor the behavioral rewrites
certify zero Jim ancestry, clean-room provenance or exclusive Quasar authorship.
Lee Gao's ASTC packer, Mesa/Intel tables, interfaces, notices and history remain.
