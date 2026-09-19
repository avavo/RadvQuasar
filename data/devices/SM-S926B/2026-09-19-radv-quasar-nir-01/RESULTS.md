# 2026-09-19 — Quasar compiles RADV's NIR: the explicit-io blocker is closed

The single blocker from `2026-09-19-radv-quasar-icd-01` was that RADV runs
`nir_lower_explicit_io` before the compute hook, so the NIR arriving at the
Quasar seam has no derefs left and `sgpu_nir_lower()` refused it. That is
fixed. Nothing else was changed.

## The NIR, read from the device instead of assumed

An earlier dump was taken with `RADV_DEBUG=nir` and turned out to be the
**post**-`radv_postprocess_nir` shader that ACO sees — already lowered to
`load_global_amd` and AMD arg intrinsics. Designing against it would have been
wrong. A `SGPU_NIR_DUMP=1` hook was added inside
`sgpu_nir_compile_program()` so the shader is printed exactly as the seam
receives it:

```
32x3   %0 = @load_local_invocation_id
32x3   %2 = @vulkan_resource_index (%1 (0x0)) (desc_set=0, binding=0, desc_type=SSBO)
32x3   %3 = @load_vulkan_descriptor (%2)
32     %5 = ishl %0.x, %4 (0x2)
32     %6 = iadd %3.z, %5
32x2   %7 = vec2 %3.x, %3.y
32     %8 = @load_ssbo (%7, %6)
32    %10 = iadd %8, %9 (0x1)
32x3  %12 = @load_vulkan_descriptor (... desc_set=0, binding=1 ...)
32    %13 = iadd %12.z, %5
32x2  %14 = vec2 %12.x, %12.y
            @store_ssbo (%10, %14, %13)
```

`nir_address_format_vec2_index_32bit_offset` (`radv_shader.c:854`): the
address is a vec2 naming the resource plus a 32-bit byte offset.

## What was written

`quasar/src/sgpu_nir_explicit.c` — `sgpu_nir_lower_explicit()`, a fail-closed
walk that translates that form straight into the **existing** compositional
XIR and its resource table. No second resource system was created:

| NIR | XIR |
| --- | --- |
| `vulkan_resource_index` (desc_set, binding) | resource table entry; binding → descriptor slot |
| `load_vulkan_descriptor` | names the resource, nothing more |
| `ishl(local_invocation_id.x, 2)` | `LOAD_LOCAL_ID_X` + `SCALE ×4` → `VALUE_ADDR` |
| `iadd(descriptor.z, offset)` | byte offset; a non-zero descriptor base is refused, not dropped |
| `load_ssbo(res, off)` | `LOAD_SSBO` binding, `src1 = VALUE_ADDR` |
| `iadd(loaded, literal)` | `ADD` imm |
| `store_ssbo(val, res, off)` | `STORE_SSBO` binding, `src1 = VALUE_ADDR` |

`sgpu_nir_compile_program()` now tries this path first and falls back to the
deref path, which is untouched and keeps its own regressions.

A bug the compiler caught before the device did: `nir_intrinsic_desc_type()`
returns `nir_descriptor_type`, where `storage_buffer = 1`, **not** a
`VkDescriptorType` where it is 7. Comparing against the Vulkan enum would have
rejected every shader. `-Wenum-compare` flagged it; it is fixed.

## Result on the SM-S926B — `run.log`

```
XCLIPSE_NIR_EXPLICIT set0.binding0[id*4] +imm -> set0.binding1[id*4] resources=2
radv_nir_bridge path=explicit rc=0 resources=2 bytes=65536 nir_owned_by_caller=1
radv_nir_bridge program_words b080400a bf840003 be804780 be800002 f4080100
                             f8000010 f4080000 f8000000 4a020100 4a020301
                             bf89fc07 e0500000 80400001 bf8903f7 4a000081
                             e0684000 80410001 bfb00000
radv_nir_bridge program_digest=0x712c88d204ca0b4a
radv_quasar_shadow rc=0 accepted=1 bytes=65536 program_installed=0 gpu_opened=0
vkQueueSubmit=VK_SUCCESS
vkQueueWaitIdle=VK_SUCCESS
readback lanes=64 wrong=0 guard_violations=0 first=00001001 last=00001430
vk_compute=PASS
```

Against the six items asked for:

| # | Asked | Result |
| --- | --- | --- |
| 1 | compile the ICD | done, no warnings |
| 2 | re-run the same 64-lane Vulkan test | done |
| 3 | `sgpu_nir_compile_program()` returns success | **yes — `rc=0`, on RADV's own NIR, from a real `vkCreateComputePipelines`** |
| 4 | the executed shader is Quasar, not ACO | **no — `program_installed=0`** (see below) |
| 5 | `vkQueueSubmit` → Xclipse 940 → readback | yes |
| 6 | `wrong=0`, guards intact, no fault/reset/timeout | yes |

### Item 4 is not met, and saying otherwise would be false

The hook is still the **shadow**: `radv_quasar_shadow_compile()` compiles a
clone, logs the result and calls `free(program)`. ACO's binary is what RADV
installs and what the GPU ran. So the `wrong=0` on this run is ACO's result,
exactly as it was before this change. Fixing the NIR form was the blocker that
was asked for; promoting shadow to install is a different and larger problem —
see "next blocker".

### What *is* newly proven about the Quasar program

The 18 words the Quasar compiler produced from RADV's NIR are **identical,
word for word**, to the `lane_add` image pinned in `tests/test_xirp_multi.c` —
the program that ran `address_gpu=PASS 23/23` on this device in
`2026-09-19-address-01`. Host and device now agree on the same digest,
`0x712c88d204ca0b4a`, and the host suite asserts it so a future encoder change
cannot silently move the RADV path.

So: RADV's NIR for `B[id] = A[id] + 1` compiles, through Quasar, to machine
code this GPU has already executed correctly for that exact operation. That is
strong evidence — and still not the same claim as "the GPU executed it in this
dispatch".

## Status separation

**PROVEN ON S926B**
* `sgpu_nir_compile_program()` accepts RADV's post-`nir_lower_explicit_io` NIR
  from a real `vkCreateComputePipelines` and returns 0, resolving two bindings.
* The bytes it emits equal the hardware-proven `lane_add` program.
* The dispatch completes: `vkQueueSubmit` / `vkQueueWaitIdle`, `wrong=0`,
  `guard_violations=0`, no fault, reset or timeout (shader compiled by ACO).

**PROVEN ON HOST ONLY**
* `xir_prog_unit=PASS 26/16`, `xirp_multi_unit=PASS 24/55`,
  `isa_unit=PASS 32/13`, including the new digest anchor.

**NOT PROVEN**
* That the Xclipse 940 executed a Quasar-produced program in this path.
  `program_installed=0`.

## Next blocker, concretely

Installing the Quasar program means satisfying RADV's dispatch ABI, not
Quasar's. The captured Quasar program takes its descriptor-table pointer from
user SGPR 2 and the high half from `s_getpc_b64`, carries its metadata at
`+0x140` and is bound by Quasar's own `SET_SH_REG` sequence. RADV lays out
user SGPRs from `radv_shader_args`, uploads descriptors its own way and emits
its own `COMPUTE_PGM_*` state. So the encoder needs a mode that targets RADV's
calling convention, and the result has to be handed to
`radv_aco_build_shader_binary`'s callback contract as a
`radv_shader_binary_legacy` with a matching `ac_shader_config`.
