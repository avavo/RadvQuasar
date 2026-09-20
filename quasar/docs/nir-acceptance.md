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
| multiple basic blocks | refused | UNSUPPORTED | see §4. Note this is narrower than "any control flow": the NIR flattens if/else into bcsel and unrolls constant-trip loops before this pass sees them, so those arrive as one block and are accepted |
| `load_const`, scalar 32-bit | accepted, folded | PROVEN ON S926B | non-scalar or non-32-bit refused |
| `nir_op_mov` | scalar, or `desc.z`, or a local-id component | PROVEN ON S926B | a swizzle on a scalar is refused rather than ignored |
| `nir_op_vec2(desc.x, desc.y)` | names a resource | PROVEN ON S926B | any other vec2 refused |
| `nir_op_iadd` reg + literal | any 32-bit literal | PROVEN ON S926B | swept on this device: 1..64 in the inline field as 0x80+k, >=65 as src0=255 plus a trailing literal DWORD, 0 folded as the identity. 16 values executed |
| `nir_op_bcsel` | accepted | PROVEN ON S926B | the compare feeding it is emitted lazily at this point, because VCC is a single wave register |
| `nir_op_iadd` reg + reg | accepted | PROVEN ON S926B | `v_add_nc_u32` with two distinct VGPR operands; `vk_live3`/`vk_live4` |
| `nir_op_iadd` const + const | folded | PROVEN HOST ONLY | never reaches the GPU |
| `nir_op_ishl` / `nir_op_imul` by 2 or 4 | `SGPU_XIRP_SCALE` | PROVEN ON S926B | emitted as repeated `v_add_nc_u32`, the only multiply with evidence |
| `ishl`/`imul` by 8 | only as the left half of the packed flatten | PROVEN ON S926B | fused into the captured `v_lshl_add_u32`; a bare shift by 8 has no emitter |
| any other multiplier or shift | refused | UNSUPPORTED | no executed encoding |
| `iand`, `ior`, `ixor`, `umin`, `umax`, `ushr`, `ishr`, variable `ishl` | accepted | PROVEN ON S926B | VOP2 register/register; opcodes read from ACO binaries on this device |
| `ineg` + `iadd` (i.e. `a - b`) | fused into `v_sub_nc_u32` | PROVEN ON S926B | NIR never emits `isub`; a bare `ineg` elsewhere is refused |
| `inot` | scalar 32-bit | PROVEN ON S926B | VOP1 `v_not_b32`; binding-hole case reads 0 and writes 2 |
| `ult` + `b2i32` / `bcsel` | one live predicate in VCC | PROVEN ON S926B | alternating lanes cover true/false; a second simultaneous predicate is refused |
| `imul` (variable) | refused | NOT TESTED | VOP3 encoding dumped but no two-word emitter yet |
| 64-bit, vectors, conversions | refused | NOT TESTED | pass refuses `bit_size != 32` up front |
| `load_local_invocation_id` | accepted | PROVEN ON S926B | component materialised on first use |
| `load_workgroup_id.x` | measured three-user-SGPR ABI only | PROVEN ON S926B | TGID.x copied from s3; 8-workgroup grid executed |
| `load_workgroup_id.y/z`, `load_num_workgroups`, `load_global_invocation_id` | refused as unsupported intrinsic/component | UNSUPPORTED | see §5 |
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

Three new instruction shapes were decoded from this device. Two are now
implemented and device-proven; the VOP3 multiply remains pending:

| Operation | Encoding observed | Shape |
| --- | --- | --- |
| `not` | `v_not_b32`, VOP1 op `0x37` | **PROVEN ON S926B** |
| `imul` (variable) | `v_mul_lo_u32`, VOP3 op `0x32c` | NOT TESTED; two-word emitter absent |
| compare + select | `v_cmp_lt_u32` VOPC `0x49`, then `v_cndmask_b32` VOP2 `0x01` | **PROVEN ON S926B**, writes and reads VCC |

The compare/select pair made VCC explicit tracked state. The current model
permits one live predicate and refuses overwrite or a dangling predicate;
this is predication inside one block, not CFG support.

## 3b. Why the remaining set needs device work

The blocker is no longer structural — the frontend and encoder can both carry
an arbitrary instruction list now. It is that **each opcode needs an encoding
this device has been observed to execute.** The encodings in hand came from
two places, both specific to this part:

* words captured from the Samsung compiler's own kernels;
* words read out of the ACO binary compiled for the SM-S926B in the same ICD
  (that is where the packed-id `lshr 10` / `and 7` / `v_lshl_add_u32` sequence
  came from).

That procedure is complete for the listed VOP2, VOP1 and VOPC/VCC subset.
Variable multiply remains `NOT TESTED` in Quasar: its ACO VOP3 encoding is
known, but a safe two-word instruction emitter has not been implemented.

---

## 4. Control flow — narrower than it looks

`sgpu_nir_lower_explicit` refuses anything that is not exactly one
`nir_cf_node_block`, and the XIR has no branch, label or phi. But that is not
the same as refusing control flow, and the difference was **measured** rather
than assumed:

| Source form | What NIR delivers | Status |
| --- | --- | --- |
| `if`/`else` producing a value | `ult` + `bcsel`, one block | PROVEN ON S926B |
| nested `if` producing a value | two `bcsel`, one block | PROVEN ON S926B |
| `for` with a constant trip count | unrolled, one block | PROVEN ON S926B |
| `if`/`else` with a **store** in each arm | multiple blocks | UNSUPPORTED |
| `for` with a **variable** trip count | multiple blocks | UNSUPPORTED |

RADV's NIR flattens the first three before the Quasar seam sees them, so what
actually needs a CFG is narrower: a **conditional side effect**, and a
**variable-trip loop**.

An earlier version of this document claimed control flow blocked "most real
code". That was wrong, and the correction is worth keeping visible: the
boundary has to be measured, not inferred from the fact that the backend has no
branch instruction.

The two remaining cases have very different costs:

* **Conditional store** needs an execution mask — `v_cmp`, then
  `s_and_saveexec_b64`, the body, and restoring `exec`. Those scalar encodings
  have not been dumped from this part yet. The allocator does **not** change,
  because execution stays linear, so this is encoding to measure.
* **Variable-trip loop** needs a backward branch and live ranges over a graph.
  Inside a loop a value defined after a use is still live on the next
  iteration, which a linear instruction index cannot express. This is the one
  that requires rewriting the liveness analysis.

### Predicates and VCC

`v_cmp_lt_u32` writes VCC, a single wave-wide register, so two predicates
cannot be live at once. NIR is free to schedule both compares of a nested
select before either use, and the second would clobber the first — which is
exactly what happened, and it failed closed with `-ENOTSUP` rather than
producing wrong results.

The pass emits the compare **lazily**, at the point of its consumer, keeping
each VCC live range one instruction long. A predicate used twice emits the
compare twice, which is correct and cheaper than spilling VCC to an SGPR pair.
A construction needing two simultaneous predicates would still need that spill.

---

## 5. Workgroup ids and global invocation id

TGID.x is now measured and proven. With three user SGPRs ACO emits
`s_mov_b32 s0, s3` and `RSRC2=0x00000086`; Quasar copies `s3` to an allocated
VGPR before descriptor loads overwrite `s[0:3]`. A grid of eight workgroups,
64 local lanes each, wrote one distinct checked output per workgroup and
matched ACO exactly.

The gate deliberately ties support to that measured layout. Any other
user-SGPR count is refused, as are TGID.y/z, local Z, `load_num_workgroups`
and `load_global_invocation_id`. The latter is not silently equated with local
id: composing global id will need the full dimensional rules and evidence.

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
