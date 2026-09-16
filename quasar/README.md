# Quasar

Active engineering module for the experimental Xclipse940 / Exynos2400 backend.
Former module name: `radv-xclipse940`. Historical builds and evidence keep their
original names and hashes outside this active source directory.

See the [repository overview](../README.md), [current status](../PORT_STATUS.md)
and [build guide](BUILDING.md).

## Layers

- Mesa SPIR-V frontend and canonical NIR: `sgpu_nir_frontend.c`.
- Restricted semantic lowering: `sgpu_nir_lower.c`; exact observed cases only.
- Xclipse IR: `sgpu_xir.c/.h`; byte offsets and resource contract, fail-closed.
- Native profile encoder: `sgpu_program.c`; opaque capture-derived forms.
- Reusable CPU program and checked binding contract: `sgpu_pipeline.c`;
  used by the NIR Android client and verified with repeated GPU dispatches.
- SPIR-V/NIR pipeline constructor: `sgpu_pipeline_nir.c`; owns temporary NIR
  and returns the CPU pipeline. GPU dispatch adapter: `sgpu_pipeline_dispatch.c`.
- Submission/resource lifecycle: `sgpu_submit.c`; actual Samsung SGPU UAPI.
- Persistent pipeline adapter: `sgpu_pipeline_session.c`; owns the uploaded GPU
  copy independently of the CPU pipeline. NIR scalar SSBO[16] += 1 is verified
  across repeated dispatches without CPU feedback; other alias forms are rejected.

The legacy SPIR-V parser remains an independent comparison path. Introducing
XIR does not imply arbitrary offsets, generic ISA lowering or a complete Vulkan
driver. Hardware names and ABI identifiers are not Quasar branding.

## Source layout

`include/`, `src/`, `tools/`, `tests/`, `scripts/`, `profiles/`, `compat/`
and `docs/` retain their technical roles. Existing Meson project name is now
`quasar`; PowerShell/NDK scripts are the validated build route for the probes
and restricted NIR client. Meson does not yet provide the complete NIR build.

NIR, SGPU compute, fences and readbacks have evidence in the repository.
Historical notes saying those were untested describe their original dates.
