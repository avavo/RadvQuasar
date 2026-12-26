# Quasar 0.5.0 Xclipse R3 and R12 review

## References

The [RADV Xclipse r3 release](https://github.com/paulowesll/mesa/releases/tag/xclipse-r3)
identifies commit `31c86e2d658093e4f015be1018bdd184ddbd6261` on Mesa 26.3.
The release notes credit patches by `luancastro`. The supplied `radv-xclipse-r12.zip`
contains a binary and metadata only. Its metadata describes an additional
`ITERATE_FLUSH` change for shader-readable depth before the 960. Its source and
exact diff were unavailable. The package SHA-256 is `3308ec7d8fbe5a07eafdabb3719865e46aa19f7bb814c5b078070e0d1994d37d`.

The official Mesa base was refreshed to `83f308a58e9c16c5730690944be77f639149bb1d`. The 14 upstream
changes since the previous base are Intel-only and were applied without
local overlays. No restricted Mesa directories were changed.

## Changes in this revision

- Reserve one CU for pixel waves on supported Xclipse devices with more than two usable CUs per shader array.
- Restore GS output state when geometry or mesh shaders are bound or unbound.
- Re-emit framebuffer state when dynamic rendering resumes on Xclipse.
- Limit kernel submissions to 16 IBs on supported Xclipse models, accounting for preambles and postambles.
- Set the depth iterate-flush bit for shader-readable depth on supported pre-960 register layouts.

The implementation adapts the observed behavior to Quasar's existing policies, including the Xclipse 540 profile. The 540 behavior is a policy extension and has not been validated on hardware.
The R3 release also changes Android loading, memory, BC conversion and other
paths. The existing Quasar implementations differ and require separate device
comparisons. This review does not establish full R3 equivalence or a BOTW fix.

## Validation limits

Host policy tests and Android compilation verify the new code paths at build
time. BOTW, Xclipse 530/540/920/940 rendering, kernel submission behavior and Vulkan
CTS still require device testing. Preserve the original upstream notices when
changing any imported Mesa code.
