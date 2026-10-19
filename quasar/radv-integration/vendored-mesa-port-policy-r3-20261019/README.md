# Port-policy third round — 19 October 2026

Historical round; the working source continues in [r4](../../../docs/investigations/port-policy-platform-r4-20261019.md).

[source.json](source.json) derives from the validated second-round profile and
pins 13,025 inputs: thirteen changed inputs and two new routing-test inputs.
It consolidates the Android sync header, removes unused Android dependencies,
shares texture-decoder routing, generates paired image-view descriptors in
order and selects the GS output register through the Quasar policy.

The canonical Google/Android header and its notices remain intact. The prior
profiles and delivered packages retain their original identities.

Fresh Android build and host comparisons pass. Twenty-one native Wi-Fi ADB
controls pass; 28 BCn pairs preserve exact readback bytes/status. CPU quality
failures remain recorded separately from byte equivalence. Candidate SHA-256:
`0ad8b3f6578b9290b7f346ef5614e93ecdab6fc7e8ce748e0dc9c865102b5692`.
All six GPU fault counters stay unchanged. No game/FPS or full CTS claim.

[Implementation, source comparison and validation](../../../docs/investigations/port-policy-routing-r3-20261019.md).
Use this profile explicitly with `build-vendored-mesa.ps1`; defaults still
select the historical R4 RE4 Auto profile.
