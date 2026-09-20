# T8 — what the Quasar frontend accepts, and why it refuses the rest

Status tags: `PROVEN ON S926B` (executed and read back on the device),
`PROVEN HOST ONLY`, `INFERENCE`, `NOT PROVEN`, `UNSUPPORTED`.

There are two NIR entry points, and only one of them is on the RADV path:

| Pass | File | Reject tag | Used by |
| --- | --- | --- | --- |
| explicit-IO lowering | `src/sgpu_nir_explicit.c` | `XCLIPSE_NIR_EXPLICIT_REJECT` | the RADV install path |
| legacy deref lowering | `src/sgpu_nir_lower.c` | `XCLIPSE_NIR_REJECT` | Quasar's own SPIR-V frontend only |

RADV runs `nir_lower_explicit_io` inside `radv_shader_spirv_to_nir`, before
the compute hook, so the shader arriving at the Quasar seam has no derefs
left. The legacy pass therefore never matches a RADV shader; its refusal is
the *second* line in a rejection log and is not the reason the shader was
turned down.

---

## 1. The structural finding

Before this pass of work, both the frontend and the encoder were single-shape
pipelines:

* `sgpu_nir_lower_explicit` walked the NIR only to *record facts* into scalar
  variables — `bool have_load, have_store, have_add`, one set of
  `load_set/load_binding/load_offset` — and then rebuilt a program from those
  booleans in a fixed order. At most one load, one add and one store could
  ever be expressed.
* `encode_ssbo` flattened the program into one `struct plan` with the same
  single-slot structure and emitted from those slots, under a grammar written
  out in its own comment: `source [SCALE] [LOAD_SSBO] [ADD] STORE_SSBO END`.

The consequence is the part worth recording: **the linear-scan register
allocator delivered in P5 was unreachable in practice.** It was correct, it
had host tests, and no shader could give it more than a handful of values to
allocate, because neither stage could express one. "Add more ALU opcodes" was
therefore not the next step; the next step was making both stages sequential.

Both are now instruction-by-instruction:

* the frontend maps each NIR SSA def to an XIR value and emits as it walks;
* the encoder walks the XIR list and emits one instruction at a time, reading
  physical registers from the allocation and *deriving* the waits
  (`s_waitcnt lgkmcnt(0)` before the first buffer access, `s_waitcnt vmcnt(0)`
  before the first read of a value still in flight) instead of placing them by
  hand.

For the programs that were already proven this reproduces the previous byte
sequence exactly — `golden_equivalence=1` in the host suite, and identical
`exec_size`/`RSRC3` for every case of the device matrix.

---

## 2. Acceptance table (explicit-IO pass)

| NIR feature | Condition | Status | Note |
| --- | --- | --- | --- |
| `MESA_SHADER_COMPUTE` | any other stage refused | UNSUPPORTED | graphics is out of scope |
| variable workgroup size | refused | UNSUPPORTED | size must be known at compile time |
| workgroup `N × 1 × 1` | N from 1 to 1024 | PROVEN ON S926B | `v0` carries the workgroup-relative index across all waves |
| workgroup `8 × 8 × 1` | packed ids | PROVEN ON S926B | extraction constants read from the ACO binary on this device |
| workgroup Y other than 8×8 | refused | UNSUPPORTED | only that packing has been measured |
| workgroup Z > 1 | refused | UNSUPPORTED | needs `TIDIG_COMP_CNT=2`; delivery never measured on this part |
| multiple basic blocks / any CF | refused | UNSUPPORTED | see §4 |
| `load_const`, scalar 32-bit | accepted, folded | PROVEN ON S926B | non-scalar or non-32-bit refused |
| `nir_op_mov` | scalar, or `desc.z`, or a local-id component | PROVEN ON S926B | a swizzle on a scalar is refused rather than ignored |
| `nir_op_vec2(desc.x, desc.y)` | names a resource | PROVEN ON S926B | any other vec2 refused |
| `nir_op_iadd` reg + literal | literal ∈ {1}, or {2} over a load at byte 0 | PROVEN ON S926B | the VOP2 inline field encodes 0..64, but only these have run — field width is not evidence |
| `nir_op_iadd` reg + reg | accepted | PROVEN ON S926B | `v_add_nc_u32` with two distinct VGPR operands; `vk_live3`/`vk_live4` |
| `nir_op_iadd` const + const | folded | PROVEN HOST ONLY | never reaches the GPU |
| `nir_op_ishl` / `nir_op_imul` by 2 or 4 | `SGPU_XIRP_SCALE` | PROVEN ON S926B | emitted as repeated `v_add_nc_u32`, the only multiply with evidence |
| `ishl`/`imul` by 8 | only as the left half of the packed flatten | PROVEN ON S926B | fused into the captured `v_lshl_add_u32`; a bare shift by 8 has no emitter |
| any other multiplier or shift | refused | UNSUPPORTED | no executed encoding |
| `iand`, `ior`, `ixor`, `umin`, `umax`, `ushr`, `ishr`, variable `ishl` | accepted | PROVEN ON S926B | VOP2 register/register; opcodes read from ACO binaries on this device |
| `ineg` + `iadd` (i.e. `a - b`) | fused into `v_sub_nc_u32` | PROVEN ON S926B | NIR never emits `isub`; a bare `ineg` elsewhere is refused |
| `not`, `imul` (variable), compare, select | refused | NOT TESTED | encodings dumped and decoded from this device but not implemented; see §3 |
| 64-bit, vectors, conversions | refused | NOT TESTED | pass refuses `bit_size != 32` up front |
| `load_local_invocation_id` | accepted | PROVEN ON S926B | component materialised on first use |
| `load_workgroup_id`, `load_num_workgroups`, `load_global_invocation_id` | refused as unsupported intrinsic | UNSUPPORTED | see §5 |
| `vulkan_resource_index` | constant, zero array index, storage buffer | PROVEN ON S926B | a non-zero array index is refused, not clamped |
| `load_vulkan_descriptor` | storage buffer only | PROVEN ON S926B | UBO/image descriptor types refused |
| `load_ssbo` | scalar 32-bit, any count | PROVEN ON S926B | 2 loads proven; the limit is the XIR budget, not a fixed slot |
| `store_ssbo` | scalar 32-bit, write mask 1 | PROVEN ON S926B | at least one store required |
| descriptor base offset `desc.z` non-zero | refused | UNSUPPORTED | refused rather than silently dropped |
| resources per shader | up to `SGPU_XIRP_MAX_RESOURCES` = 4 | 3 PROVEN ON S926B | slot *i* occupies `s[4i:4i+3]`; slot 2 executed, slot 3 INFERENCE |
| shared memory, barriers, atomics, images, samplers | refused | NOT TESTED | nothing emitted, nothing measured |

Everything not listed falls through to `unsupported intrinsic` or
`unsupported NIR instruction` and fails closed: `program_installed=0`,
`aco_compiled=0`, and `vkCreateComputePipelines` fails.

---

## 3. The ALU set, and what is left

Nine integer operations now execute on the device with an ACO control on the
same SPIR-V in the same ICD: `sub`, `and`, `or`, `xor`, `min`, `max`, `shl`,
`lshr`, `ashr`. Each opcode was read out of an ACO binary compiled for this
SM-S926B (`RADV_QUASAR_DUMP_ACO=1`), one shader per operation. Evidence:
`data/devices/SM-S926B/2026-09-20-p6-02-alu/`.

Two details worth keeping in view:

* The shifts are the **reverse** forms (`v_lshlrev_b32` and friends): the
  shift amount goes in `src0` and the value in `vsrc1`. The encoder swaps them
  explicitly, because getting it backwards is wrong silently.
* `v_lshrrev_b32 = 0x19` independently matches the opcode the packed local-id
  extraction has been executing since the 8x8x1 work — a cross-check that the
  operand fields are being read correctly, not just plausibly.

Three encodings have been **dumped and decoded from this device but not
implemented**, because each is a new instruction *shape* rather than another
opcode in the VOP2 slot:

| Operation | Encoding observed | Shape |
| --- | --- | --- |
| `not` | `v_not_b32`, VOP1 op `0x37` | single operand |
| `imul` (variable) | `v_mul_lo_u32`, VOP3 op `0x32c` | two words |
| compare + select | `v_cmp_lt_u32` VOPC `0x49`, then `v_cndmask_b32` VOP2 `0x01` | writes and reads VCC |

The compare/select pair is the interesting one: it is also the first thing
that needs VCC as tracked state, which is the same machinery a branch will
need. That makes it the natural bridge to control flow rather than just one
more arithmetic operation.

## 3b. Why the remaining set needs device work

The blocker is no longer structural — the frontend and encoder can both carry
an arbitrary instruction list now. It is that **each opcode needs an encoding
this device has been observed to execute.** The encodings in hand came from
two places, both specific to this part:

* words captured from the Samsung compiler's own kernels;
* words read out of the ACO binary compiled for the SM-S926B in the same ICD
  (that is where the packed-id `lshr 10` / `and 7` / `v_lshl_add_u32` sequence
  came from).

Adding `isub`/`and`/`or`/`xor`/compare/select is the same procedure repeated:
write a shader that uses the op, dump the ACO binary for it on this device,
read the operand fields, emit the same encoding from Quasar, and run it. It
is bounded work, but it is device work, not a table that can be filled in from
an ISA document for a different Xclipse or a discrete AMD part. Until that is
done these stay `NOT TESTED`, not `UNSUPPORTED` — nothing has shown the
hardware cannot do them.

---

## 4. Control flow

`sgpu_nir_lower_explicit` refuses anything that is not exactly one
`nir_cf_node_block`. The XIR has no branch, no label and no phi, and the
encoder emits a straight line ending in `s_endpgm`.

This is genuinely untouched work rather than a near miss: it needs a branch
encoding, a notion of basic blocks in XIR, and an allocator that computes live
ranges across a control-flow graph rather than over one linear instruction
index. The current allocator's live range is a pair of instruction indices,
which is only meaningful inside one block.

---

## 5. Workgroup ids and global invocation id

The frontend refuses `load_workgroup_id` and `load_global_invocation_id`, and
the launch-configuration check refuses any program claiming to read a
workgroup id (`SGPU_CONFIG_REJECT_BLOCK_ID`). Two independent derivations have
to agree that the shader reads no workgroup id before anything installs.

The concrete gap: `RSRC2` has `TGID_X/Y/Z_EN` bits that make the hardware
preload the workgroup id into the SGPR just past the user SGPRs, and nothing
has measured which SGPR that is on this part or confirmed the preload happens.
Until that is measured, a dispatch of more than one workgroup would have every
workgroup compute the same addresses, so it fails closed instead.

`local_invocation_id` and `global_invocation_id` are deliberately not treated
as interchangeable anywhere in the pass; the proven cases are all
single-workgroup dispatches where they happen to coincide, and that
coincidence is not relied on — the shaders read `gl_LocalInvocationID`
explicitly.

---

## 6. Limits that are budgets, not hardware

| Limit | Value | Why |
| --- | --- | --- |
| `SGPU_XIRP_MAX_INSTRS` | 12 | XIR program budget; raising it costs nothing but a rebuild |
| `SGPU_XIRP_MAX_VALUE_ID` | 32 | virtual value space |
| `SGPU_XIRP_MAX_VGPRS` | 16 | allocator ceiling; spilling is `UNSUPPORTED` by design |
| `SGPU_XIRP_MAX_RESOURCES` | 4 | slot *i* → `s[4i:4i+3]`, so four slots reach `s15` |

A program that exceeds any of these is refused with a named reason. None of
them is a claim about the Xclipse 940.
