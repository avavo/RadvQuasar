# Shader ISA

> Documento histórico preservado na reorganização de 2026-10-03.
> Para o estado vigente, consultar [estado atual](../../../docs/current-status.md).

**Status (updated 2026-09-07):** a native shader BO was captured from a controlled
Samsung dispatch and executed by a separate submit probe. The instruction format
and ISA are still not decoded with confidence.

The [shader report](../../../data/devices/SM-S926B/2026-09-07-shader-01/RESULTS.md)
records the BO hash, VA, dispatch state, fence and readback. The bytes are
evidence of an executable program, not yet a portable ISA specification.

The new Etapa 5 analysis inspected the stripped AArch64 `vulkan.samsung.so` and found strings and code references associated with SPIR-V, shader compilation, opcode translation, hardware opcode selection, instruction emission, and encoding. Relevant names include `SCEmitterGFX103.cpp`, `SCAsmEncoder.cpp`, `SCAsmEncoder.hpp`, `GetOpcode`, `gen_opcode`, `XlateOpcode`, `GetHwOpcode`, `EncodeDPP`, `EncodeSDWA`, `EncodeWaitDepctr`, `EncodeImmediateBuffer`, `EncodeMaccDelay`, `SCEmitVOp1`, `SCEmitScratch`, `SCEmitFlat`, VOPC/VOP1/VOP2/VOP3/VOP3P, DPP8, and DPP16.

The ELF is AArch64, stripped, and carries BuildID `7b6134ba45f561f28b006e07ef075b4d4c429bcd`. The `.text` virtual address was correctly distinguished from the file offset: the disassembly began at `0x143fb30`. This produced real AArch64 instructions, but the first inspected region was not proven to be shader compilation code.

| Evidence | Defensible interpretation |
| --- | --- |
| SPIR-V, shader, compiler, pipeline strings | The vendor binary contains shader-related components or diagnostics. |
| `GetOpcode`, `XlateOpcode`, `GetHwOpcode`, `gen_opcode` | Strong static evidence of opcode-handling concepts; stripped strings are not symbols by themselves. |
| `SCAsmEncoder*`, `Encode*`, VOP/DPP families | Strong evidence of an internal assembly/encoding vocabulary. |
| References ending at `__android_log_print` | Some occurrences are logging/debug paths, not the implementation named by the string. |
| `gfx10_4_GEN` and `MGFX*_GEN` | Do not prove that Xclipse 940 is GFX10.4 or that a specific backend is used at runtime. |
| Captured program BO and changed output | Confirms a program was consumed by the GPU path and produced the controlled effect. |
| Real AArch64 disassembly | Confirms native CPU code inspection, not the ISA of the generated shader. |

The current classification is therefore **runtime-linked shader bytes captured,
but ISA still undecoded**. The chain `controlled SPIR-V → Samsung-generated
binary → runtime execution` is now present for one program; native instruction
correlation, portability and independent code generation remain open.

## Required next evidence

The next requirement is to separate code from metadata, relocate the program,
and correlate one shader operation with a stable byte delta and runtime result.
Keep textual diagnostics, compiler labels, and log strings separate from actual
ISA bytes. Do not infer AMD/GFX10 ISA from the UAPI names.

## References

[1]: ../../../reports/new-results-analysis.md "Analysis of the new results package"
[2]: ../../../reports/5-dois-meios-essenciais.md "Five essential discoveries"
[3]: https://registry.khronos.org/vulkan/specs/1.3-extensions/html/ "Vulkan API specification"
