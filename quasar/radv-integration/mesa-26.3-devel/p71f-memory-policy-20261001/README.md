# 0017 — p71e memory policy, preserving 0016/RMILAYOUT

Apply `0017-p71f-foreign-dmabuf-policy.patch` after 0001–0016 on the exact
Mesa `e1f3f372` base. Five RADV files; no compiler/PM4 changes.

Xclipse 940 only, default: foreign/unknown DMA_BUF exporters are rejected in
GetMemoryFdProperties before winsys import. Native drm/amdgpu/sgpu exporters
are retained, with non-host-visible import types. AHB host-visible allocation
is rejected; AHB properties use the same import mask. OPAQUE_FD is preserved.
This recreates the p71e package's observable policy without reverting our
RMILAYOUT default to its older setting.

`RADV_XCLIPSE_IMPORT_HOST_VISIBLE=1` disables the policy. If the environment
variable is absent, Android property `debug.radv_xclipse_import_host_visible`
is read directly, without the legacy 32-character property-name truncation.
Explicit environment `=0` takes precedence over property `=1`.

**PROVEN on SM-S926B** for API policy, native DMA_BUF roundtrip, opaque placed
mapping + GPU transfers, AHB direct/blit image transfers and regressions.
220/220 readbacks equal to 0016; 210/220 against stock; ABI 9/3/0, P6 35/2/0.
**32-bit game FPS / actual Wrapper auto fallback: NOT TESTED.**

This is a functional reconstruction from the supplied binary and the
collaborator's report, not a claim of identical original source or bytes.
[Evidence and commands](../../../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md).
