# Port-policy second round — 19 October 2026

Historical validated profile. The current tree uses the
[third-round profile](../vendored-mesa-port-policy-r3-20261019/README.md).
Rebuilding this second round requires restoring its pinned inputs.

[source.json](source.json) derives from the validated first-round profile and
pins 13,023 inputs: eight changed inputs and two new integration-test inputs.
The prior profile and delivered MM Memory r2 package retain their identities.

DRM admission, chip-family compatibility, texture/geometry capabilities,
tiling overrides, BO cache eligibility/import ownership and shader-cache
defaults are expressed by Quasar policies. Advertised values, required public
interfaces and hardware constants are preserved.

The final 874-step Android build, eight host integration configurations and
19 focused USB native runs pass. Candidate library SHA-256:
`5da3f1fc529c286c5dbc7a6d0056e0258494b40dad03936d64fb4d7595a593e8`.
Capabilities, queried core features and cache UUID remain identical; DMA
import and default cache writes pass with unchanged GPU fault counters.
No game/FPS or full CTS result is claimed.

See the [implementation and evidence](../../../docs/investigations/port-policy-integration-r2-20261019.md).
Use this profile explicitly with `build-vendored-mesa.ps1`; helper defaults
still select the older R4 RE4 Auto manifest.
