# Reset and Recovery

> Documento histórico preservado na reorganização de 2026-10-03.
> Para o estado vigente, consultar [estado atual](../../../docs/current-status.md).

**Status (updated 2026-09-07):** one intentional bad IB mapping produced a
context reset and page fault; the process was then able to run fresh contexts
successfully. A full reset/recovery matrix remains open.

Evidence: [failed submit](../../../data/devices/SM-S926B/2026-09-07-cs-01/submit-01.log),
[successful submits](../../../data/devices/SM-S926B/2026-09-07-shader-01/RESULTS.md).

## Purpose

Define safe recovery boundaries, reset causes, GPU hang handling, and experiment rollback procedures.

## Current boundary

The project plan identifies this area as necessary for an independent Xclipse driver, but the supplied plan is not itself proof that the area has been implemented or experimentally validated. This chapter must distinguish source-backed facts, direct observations, probable interpretations, hypotheses, and discarded approaches.

## Evidence table

| Question | Evidence required | Current state | Confidence |
| --- | --- | --- | --- |
| What is known? | Raw artifact, source path, or reproducible output. | Fault/reset from missing IB EXECUTABLE; later fresh-context completion/readback. | Confirmed for this recovery observation |
| What is executable? | A test that reaches the target layer and validates a result. | Fresh contexts submit and complete after the failed context. | Confirmed for tested sequence |
| What can be reused? | License and provenance review. | Pending archive inventory. | Not established. |

## Method

Start with read-only observations and source inventory. Preserve raw outputs without cosmetic edits. Add an interpretation report beside each raw artifact. If a harness initializes a test but does not submit and validate work on the target GPU, record it as an initializer or probe rather than an execution test.

## Open questions

The chapter remains open until the relevant source paths, device revision, firmware context, safety boundary, and reproducible validation procedure are documented.

## References

[1]: https://registry.khronos.org/vulkan/specs/1.3-extensions/html/ "Vulkan API specification"
[2]: https://source.android.com/docs/core/architecture/vndk/linker-namespace "Android linker namespaces"
