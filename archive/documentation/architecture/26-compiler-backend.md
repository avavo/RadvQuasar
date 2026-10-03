# Compiler Backend

> Documento histórico preservado na reorganização de 2026-10-03.
> Para o estado vigente, consultar [estado atual](../../../docs/current-status.md).

**Status (updated 2026-09-07):** no open Xclipse compiler backend is present.
The project now has a controlled SPIR-V input and a captured executable BO from
the Samsung compiler, but has not decoded or regenerated that program.

The package contains a Vulkan probe with embedded SPIR-V and calls to pipeline executable property interfaces. It does not contain a NIR/LLVM lowering pass, instruction selector, register allocator, code emitter, assembler, or disassembler for Xclipse. The Samsung source release contains kernel-side GPU support and register/firmware material, which is useful reference evidence but is not a user-space compiler backend.

| Needed component | Current state |
| --- | --- |
| Shader IR input | Minimal SPIR-V exists in the probe. |
| Xclipse instruction specification | Not established; executable bytes are captured but opaque. |
| Instruction selection | Not present. |
| Register allocation | Not present. |
| Code emission | Not present. |
| Binary validation | Not present. |
| Execution test vectors | One validated SSBO-write vector, tied to Samsung program bytes. |

The compiler phase can now begin as an evidence-driven comparison, not as an
implementation claim: separate code/metadata, relocate the program, vary one
GLSL operation, and compare bytes. A NIR/ACO backend still requires an ISA and
ABI model plus file-level license review.

## References

[1]: https://registry.khronos.org/vulkan/specs/1.3-extensions/html/ "Vulkan API specification"
[2]: https://quickshare.samsungcloud.com/cN3RdfqvjU6y "Quick Share archive supplied for Xclipse Open Project analysis"
