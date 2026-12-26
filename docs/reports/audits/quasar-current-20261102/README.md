# Current provenance recheck — 2 November 2026

The [current profile](../../../../quasar/radv-integration/vendored-mesa-refresh-20261102/source.json)
uses Mesa `a1c054214a4a3fdd260e7925429a0221614f7207`. The clean reference
remains JimVulkan RADV Xclipse `e4b202ed06e1cf0170d436e01b0ff633036de7d6`.

| Detector | Result |
| --- | ---: |
| [Same-file changed context](public/context.json) | 0 lines |
| [Cross-file 40-token windows](public/cross-file.json) | 12 spans / 10 pairs |
| [Short normalized code lines](public/short-lines.json) | 44 lines |

Scope remains 226 candidate files and 120 reference files. Each current span
and short line was compared by exact `(file, tokens)` tuple with the preceding
review; all matched. [Decisions](public/review.json) preserve the reasons and
bind updated positions to the current source/profile hash. Retained material
includes register/packet protocol, DRM/Vulkan interfaces, ACO/NIR scaffolding,
allocation error handling and the normative EAC table.

The [30 October review](../quasar-current-20261030/README.md) removed an unused
ASTC swizzle helper. This refresh does not claim another removal or compare
different source scopes as a deletion. Lexical counts do not establish authorship,
zero Jim ancestry or a clean-room implementation. Required credits/notices remain.

Reproduce with `audit-port-context.py`, `audit-port-cross-file.py` and
`audit-port-short-lines.py`, selecting the current profile, its pinned archive
and the clean pinned reference. Read the detector limits in each public JSON.
[Native/build results](../../repository-refresh-20261102/README.md) are separate
evidence and do not resolve provenance by themselves.
