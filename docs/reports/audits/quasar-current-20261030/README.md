# Current provenance review — 30 October 2026

The [current manifest](../../../../quasar/radv-integration/vendored-mesa-refresh-20261030/source.json)
uses Mesa `1c3e49ad4118ad03836b2c8e5c1b6ac949b08dc2`. The reference remains
JimVulkan RADV Xclipse `e4b202ed06e1cf0170d436e01b0ff633036de7d6`.
[Manual decisions](public/review.json) bind this review to the profile hash.

| Detector | Result | Limit |
| --- | ---: | --- |
| [Same-file changed context](public/context.json) | 0 lines | Does not detect renamed/restructured code or establish authorship. |
| [Cross-file 40-token windows](public/cross-file.json) | 12 spans, 10 pairs | 226 candidate files, 120 reference files; at least 12 changed-reference tokens; scoped upstream windows excluded. |
| [Short normalized code lines](public/short-lines.json) | 44 lines | Includes API signatures, hardware bindings, workgroup declarations and normative data. |

The unused `radv_bc_astc_component` implementation was removed from
`mesa/src/amd/vulkan/radv_image_view.c`. It had no callers; the active BC4/5 view
mapping remains in `quasar_bc_view_mapping`. This is a code deletion, not a
namespace or formatting change to evade the comparator.

The [control snapshot](public/before-helper-cross-file.json) restores only that
helper to the same Mesa 27 tree, using its body from repository commit
`bc9a827cf`. All other 225 candidate hashes and all reference hashes match.
The cross-file result moves **13 → 12 spans** and **11 → 10 pairs**. To reproduce
the control, copy the current candidate files, restore the helper before
`radv_image_view_init`, and update only that file's hash in a copy of the current
profile (`json.dumps(..., indent=2)` plus final newline). The cross-file scanner's
`--candidate-root` selects that snapshot. Before/after file hashes are recorded.

Retained windows cover AMD register/packet protocol, DRM and Vulkan interfaces,
ACO state fields, NIR dispatch scaffolding, VA-allocation error handling and the
normative EAC modifier table. Each span and short line has a recorded retention
decision. The new upstream and expanded current-source scope differ from the
20 October audit; its ten spans / 42 lines are not a direct before/after cohort.
No zero-Jim ancestry, exclusive authorship or clean-room claim is made. Mesa,
AMD, Intel, JimVulkan and other applicable credits/notices remain.

Run `audit-port-context.py`, `audit-port-cross-file.py` and
`audit-port-short-lines.py` with `--profile` pointing at the current manifest,
`--archive` at its SHA-256-pinned Mesa archive, `--reference` at a clean checkout
of the pinned Jim revision, and a fresh `--output` JSON path. Read the scripts'
scope/limitations alongside the results. [Build/device controls](../../mesa-refresh-20261030/README.md)
are separate evidence; lexical similarity does not validate GPU behavior.
