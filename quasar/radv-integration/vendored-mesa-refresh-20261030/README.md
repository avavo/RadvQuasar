# Mesa 27 source profile — 30 October 2026

Upstream: `1c3e49ad4118ad03836b2c8e5c1b6ac949b08dc2`, 27.0.0-devel.
[source.json](source.json) pins 13,063 inputs, local deviations and required
absences. Its archive SHA-256 is
`17365e512a00d813f7d39b6ed777dfdced3318c0257bd5c73d486682ea3f3c96`.
The source archive is the GitHub Mesa mirror's tarball for that exact commit;
the commit was verified against the official Git remote.

Use the in-tree source with [build-vendored-mesa.ps1](../../scripts/build-vendored-mesa.ps1).
The verifier and builder default to this profile. `default` preserves the general
driver policy; `re9-debug` and `re9-perf` apply the explicit `build_variants`
definitions from the manifest. See [building](../../BUILDING.md),
[integration changes](../../../docs/investigations/mesa-refresh-20261030.md),
[validation](../../../docs/reports/mesa-refresh-20261030/README.md) and
[provenance review](../../../docs/reports/audits/quasar-current-20261030/README.md).

The new RE9 Debug library has native correctness controls. The new-base Perf
variant has not been rebuilt/tested here. Earlier delivered Debug/Perf ZIPs
retain their Mesa 26.3 identities and evidence. No game/FPS or full CTS claim
is made for this source refresh. Upstream licenses and port notices remain.
