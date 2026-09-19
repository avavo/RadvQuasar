# 2026-09-19 — RADV runs Vulkan compute on the Xclipse 940

Two firsts on this device, and one honest negative.

1. A RADV ICD built from the audited tree **enumerates the Xclipse 940 and
   creates a Vulkan compute device**.
2. A real Vulkan application ran `B[id] = A[id] + 1` over two SSBOs, 64 lanes,
   through `vkCreateComputePipelines` / `vkCmdDispatch` / `vkQueueSubmit`, and
   read back correct results. **The compiler in that path was ACO, not Quasar.**
3. The Quasar compiler **is** reached at runtime by a real
   `vkCreateComputePipelines`, and refuses the shader — fail-closed, for a
   reason that turns out to be an IR-form mismatch rather than a hardware one.

## What was needed to get there

`2026-09-19-radv-icd-probe-01` showed the prebuilt ICD enumerating zero
devices. Building from the audited tree got further and then failed on chip
identification:

```
radv: info: Found device '/dev/dri/renderD128'.
amdgpu: DRM version is 3.42.0 (< 3.54); continuing.
amdgpu: unknown (family_id, chip_external_rev): (147, 39846400)
vkEnumeratePhysicalDevices result=VK_SUCCESS count=0
```

`39846400` is `0x02600200`. The tree's `FAMILY_MGFX` case only does
`identify_chip(VANGOGH)`, and `AMDGPU_VANGOGH_RANGE` is `0x01..0xFF`
(`src/amd/addrlib/src/amdgpu_asic_addr.h:104`), so the 940's full revision
word cannot match.

### 920 vs 940 — the divergence that blocked enumeration

```
920:       chip_rev 0x00600201, gen 0, mod 0x60, external_rev 0x80, kernel family 144 (VGH)
530:       chip_rev 0x01300100, gen 1, mod 0x30, external_rev 0x0A, kernel family 147 (MGFX)
940:       chip_rev 0x02600200, gen 2, mod 0x60, external_rev 0x02600200, kernel family 147 (MGFX)
status:    divergent — the 940 reports the full revision word where the others report a small id
evidence:  measured on SM-S926B (profile.log); ICD rejection message above
action:    explicit 940 entry keyed on the exact measured value.
           NOT a widened range, which would swallow unrelated revisions.
```

Fix, versioned as `quasar/radv-integration/0002-quasar-940-profile.patch`
(32 lines, two files, kept separate from the 920 reference):

* `AC_XCLIPSE_940` added to `enum ac_xclipse_model`.
* `ac_model_from_chip_rev`: gen 2 / mod 0x60 → 940, keyed exactly.
* `ac_detect_xclipse_model`: `s5e9945` → 940.
* `FAMILY_MGFX`: if still `CHIP_UNKNOWN` and `external_rev == 0x02600200`,
  select `CHIP_VANGOGH` — chosen because the 940 shares the hybrid the 920
  documents and Quasar measured independently (GFX11 shader core, GFX10_3
  registers, GFX11 descriptors).

## Result — PROVEN ON S926B

`probe-940.log`:

```
vkEnumeratePhysicalDevices result=VK_SUCCESS count=1
device[0] name="AMD Radeon Graphics (RADV VANGOGH)" api=1.4.354 vendor=0x144d device_id=0x73a0
  queue_family[0] flags=0xf count=1     (graphics|compute|transfer|sparse)
  queue_family[1] flags=0xe count=3
  queue_family[2] flags=0x8 count=1
  memory_types=9 heaps=2   heap[0]=8 GiB  heap[1]=64 MiB
  vkCreateDevice result=VK_SUCCESS
  compute_device=READY
```

`vk-aco-add1.log` — the full Vulkan compute path, `tools/vk-compute-test.c`
with `tests/vk_add1.comp` (two SSBOs, `local_size_x = 64`):

```
vkCreateComputePipelines=VK_SUCCESS
descriptors_written bindings=2
command_buffer_recorded dispatch=1x1x1 local_size_x=64
vkQueueSubmit=VK_SUCCESS
vkQueueWaitIdle=VK_SUCCESS
readback lanes=64 wrong=0 guard_violations=0 first=00001001 last=00001430
vk_compute=PASS
```

`A[i] = 0x1000 + i*0x11`, so `first = 0x1001` and
`last = 0x1000 + 63*0x11 + 1 = 0x1430`. Both correct, all 64 lanes correct,
guards on **both** buffers intact, no fault, no reset, no timeout.

The test never computes the answer itself: it seeds A, dispatches, waits on
the queue and compares. The ICD is `dlopen`ed directly because the device is
unrooted and the Android loader would need the driver in `/vendor`.

## The Quasar seam — reached, and refused

`vk-quasar-shadow-minimal.log`, same ICD with `RADV_QUASAR_SHADOW=1`:

```
XCLIPSE_NIR_REJECT: ALU outside scalar32 mov/iadd subset
radv_quasar_shadow rc=-95 accepted=0 bytes=0 program_installed=0 gpu_opened=0
```

So `sgpu_nir_compile_program()` **is** invoked from a real
`vkCreateComputePipelines` with NIR that RADV produced, and fails closed.
That is the seam working; it is not yet the seam succeeding.

Cause, verified in the tree rather than guessed: `radv_shader.c:853` runs
`nir_lower_explicit_io` over `nir_var_mem_ssbo` inside
`radv_shader_spirv_to_nir`, which is **before** the hook in `radv_compile_cs`
(`radv_pipeline_compute.c:135`, after `radv_optimize_nir` at :133). By then
SSBO access is `load_ssbo`/`store_ssbo` with a resource index and a byte
offset. `sgpu_nir_lower()` only recognises the **deref** form
(`load_deref`/`store_deref` over `nir_deref_instr` chains) that Quasar's own
`spirv_to_nir` frontend produces without that pass. The address arithmetic the
explicit-io form introduces is what trips the "scalar32 mov/iadd" check.

This is an impedance mismatch, not a hardware limit — and the explicit-io form
is arguably a *better* match for XIR, which is already expressed in bindings
and byte offsets.

Note on the `vk_compute=FAIL` line in that log: the harness is hardcoded for
the two-SSBO 64-lane shader, and `vk_ssbo_add1.comp` writes `v[16]` on
binding 0 instead. The FAIL is a harness mismatch, not a driver result.

## Status separation

**PROVEN ON S926B**
* RADV enumerates the Xclipse 940 and creates a compute device.
* A real Vulkan compute dispatch executes correctly on the 940 through RADV,
  with ACO as the compiler: 64 lanes, two SSBOs, guards clean.
* `sgpu_nir_compile_program()` is invoked at runtime from a real
  `vkCreateComputePipelines` and fails closed.
* Quasar's own regressions are unaffected: `address_gpu=PASS 23/23` on device
  after the merge restore.

**PROVEN ON HOST ONLY**
* The ICD builds 843/843 with the Quasar sources linked in
  (`sgpu_nir_compile_program`, `sgpu_xir_emit` present in the binary).
* Host suites 26/16, 23/55, 32/13 with golden equivalence.

**INFERENCE**
* That `CHIP_VANGOGH` is the right internal chip for the 940 beyond
  enumeration. It is correct enough for device creation and one compute
  dispatch; register-level behaviour past that is untested.

**NOT PROVEN**
* Quasar compiling the shader that RADV executes. No Quasar-produced program
  has been installed into a RADV pipeline.
* Anything beyond a single dispatch: multiple submits, larger grids, other
  descriptor types, graphics, WSI.

## Next blocker, concretely

Teach `sgpu_nir_lower()` RADV's post-`nir_lower_explicit_io` form:
`vulkan_resource_index` → binding, `load_ssbo`/`store_ssbo` → XIR
load/store with the byte offset already in hand. Only then can the shadow
hook be promoted from "compiles a clone" to "installs the program RADV runs".
