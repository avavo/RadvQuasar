# Current Jim comparison — 2026-10-20

The current BC7-default profile was scanned after the runtime and HDR-prototype
changes. Reference Jim commit: `e4b202ed06e1cf0170d436e01b0ff633036de7d6`;
upstream Mesa: `3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf`.

| Detector | Result |
| --- | ---: |
| Historical same-file context | 0 |
| Cross-file exact 40-token windows, grouped | 10 spans in 9 file pairs |
| Short exact normalized code lines | 42 |

The broad scans cover 217 candidate files; the cross-file reference has 117
files. Both retained inventories have the same tokens/files as r9. `public/review.json`
records each disposition; short-line positions are updated for current code.
Matches include AMD register protocol, DRM/Vulkan/Mesa interfaces, generic
swizzle scaffolding and normative EAC constants. They are not ten independently
identified Jim routines or a percentage of the driver.

No newly identified whole Jim routine was found in the reviewed changes.
This does **not** establish zero Jim derivation: short, renamed or restructured
code can escape the scans, and prior rewrites retain historical provenance.
Mesa/AMD/Intel attribution, Lee Gao's ASTC packer and notices are preserved.

Reproduce using `audit-port-context.py`, `audit-port-cross-file.py` and
`audit-port-short-lines.py` with the explicit new source profile and the pinned
Mesa archive / clean Jim reference. `public/cross-file.json`, `public/context.json` and
`public/short-lines.json` include source identities and detector limitations.
