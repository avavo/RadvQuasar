# Command Packets

> Documento histórico preservado na reorganização de 2026-10-03.
> Para o estado vigente, consultar [estado atual](../../../docs/current-status.md).

**Status (updated 2026-09-07):** a small packet set is source-correlated and
validated: `SET_SH_REG`, `DISPATCH_DIRECT`, `ACQUIRE_MEM`, and padding `NOP`.
This is not a claim that all packets or AMDGPU packet semantics are portable.

Evidence: [decoded compute capture](../../../data/devices/SM-S926B/2026-09-07-shader-01/decoded-compute.txt)
and [independent dispatch report](../../../data/devices/SM-S926B/2026-09-07-shader-01/RESULTS.md).

## Purpose

Define packet hypotheses only from controlled captures and state which fields remain unknown or unsafe to replay.

## Current boundary

The project plan identifies this area as necessary for an independent Xclipse driver, but the supplied plan is not itself proof that the area has been implemented or experimentally validated. This chapter must distinguish source-backed facts, direct observations, probable interpretations, hypotheses, and discarded approaches.

## Evidence table

| Question | Evidence required | Current state | Confidence |
| --- | --- | --- | --- |
| What is known? | Raw artifact, source path, or reproducible output. | Packet framing plus Samsung source and decoded capture. | Confirmed for this path |
| What is executable? | A test that reaches the target layer and validates a result. | Independent IB dispatch with fence/readback. | Confirmed for this shader/queue |
| What can be reused? | License and provenance review. | Pending archive inventory. | Not established. |

## Method

Start with read-only observations and source inventory. Preserve raw outputs without cosmetic edits. Add an interpretation report beside each raw artifact. If a harness initializes a test but does not submit and validate work on the target GPU, record it as an initializer or probe rather than an execution test.

## Open questions

The chapter remains open until the relevant source paths, device revision, firmware context, safety boundary, and reproducible validation procedure are documented.

## References

[1]: https://registry.khronos.org/vulkan/specs/1.3-extensions/html/ "Vulkan API specification"
[2]: https://source.android.com/docs/core/architecture/vndk/linker-namespace "Android linker namespaces"
