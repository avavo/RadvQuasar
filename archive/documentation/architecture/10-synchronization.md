# Synchronization

> Documento histórico preservado na reorganização de 2026-10-03.
> Para o estado vigente, consultar [estado atual](../../../docs/current-status.md).

**Status (updated 2026-09-07):** CPU cache transitions and GPU completion through
`WAIT_CS` are validated for the bounded compute submit. GPU syncobj chunks and
timeline semantics remain open.

Evidence: [CS report](../../../data/devices/SM-S926B/2026-09-07-cs-01/RESULTS.md) and
[shader report](../../../data/devices/SM-S926B/2026-09-07-shader-01/RESULTS.md).

## Purpose

Document fences, sync objects, semaphores, cache visibility, timeline semantics, and completion evidence.

## Current boundary

The project plan identifies this area as necessary for an independent Xclipse driver, but the supplied plan is not itself proof that the area has been implemented or experimentally validated. This chapter must distinguish source-backed facts, direct observations, probable interpretations, hypotheses, and discarded approaches.

## Evidence table

| Question | Evidence required | Current state | Confidence |
| --- | --- | --- | --- |
| What is known? | Raw artifact, source path, or reproducible output. | `GEM_OP_CACHESYNC`, CS seqno, `WAIT_CS` and CPU readback. | Confirmed for tested path |
| What is executable? | A test that reaches the target layer and validates a result. | Fence completion plus one-word shader/CP effect. | Confirmed for tested path |
| What can be reused? | License and provenance review. | Pending archive inventory. | Not established. |

## Method

Start with read-only observations and source inventory. Preserve raw outputs without cosmetic edits. Add an interpretation report beside each raw artifact. If a harness initializes a test but does not submit and validate work on the target GPU, record it as an initializer or probe rather than an execution test.

## Open questions

The chapter remains open until the relevant source paths, device revision, firmware context, safety boundary, and reproducible validation procedure are documented.

## References

[1]: https://registry.khronos.org/vulkan/specs/1.3-extensions/html/ "Vulkan API specification"
[2]: https://source.android.com/docs/core/architecture/vndk/linker-namespace "Android linker namespaces"
