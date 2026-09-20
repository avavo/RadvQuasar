# The RADV ↔ Quasar compute ABI

Status of every claim below is tagged. `PROVEN ON S926B` means the SM-S926B
executed it and the result was read back and checked. `PROVEN HOST ONLY` means
a host regression pins it but no GPU has run it. `INFERENCE` means it follows
from a field table or from RADV's own source, and nothing has executed it.
`NOT PROVEN` and `UNSUPPORTED` mean what they say.

This document replaces the implicit contract the first installed kernel
relied on. That kernel worked, but every number in it — three user SGPRs,
descriptor set 0 in `s2`, wave64, a 64×1×1 block, `RSRC1=0x002c0000`,
`RSRC2=0x00000006`, `RSRC3=0x80000030` — was a constant in the overlay rather
than a derivation. Each one is now produced from a named input.

---

## 1. Who produces what

```
VkComputePipelineCreateInfo
        │
        ├─ RADV: radv_nir_shader_info_pass        → radv_shader_info
        │        radv_declare_shader_args         → radv_shader_args
        │                                            ├─ num_user_sgprs
        │                                            └─ user_sgprs_locs
        │                                                 .descriptor_sets[set].sgpr_idx
        │
        └─ Quasar: sgpu_nir_lower_explicit        → struct sgpu_xirp_program
                                                   + struct sgpu_xirp_bindings
                   sgpu_xirp_encode_usage         → the image
                                                   + struct sgpu_shader_usage
                                    │
                                    ▼
        sgpu_abi_check_demand()  — the two sides must agree about launch values
        sgpu_compute_config_derive() — RSRC1/2/3 from usage + layout + profile
                                    │
                                    ▼
                          radv_shader_binary_legacy
                                    │
                          RADV upload / COMPUTE_PGM_*
```

The two derivations are independent: RADV reads the NIR to decide what the
shader consumes, Quasar reads the NIR to decide what to emit. The ABI check is
where they are forced to agree.

---

## 2. User SGPRs

**Contract.** The emitted prolog is

```asm
s_version      0x400a
s_cbranch_scc0 +3
s_getpc_b64    s[0:1]     ; high half of the descriptor table address
s_mov_b32      s0, s2     ; low half, from the descriptor set pointer
s_load_dwordx4 s[4i:4i+3], s[0:1], i*16     ; one per descriptor slot
```

so the whole user-SGPR contract is one statement: **the pointer to descriptor
set 0 is in `s2`** (`SGPU_ABI_DESCRIPTOR_SGPR`). Nothing else in the user SGPR
block is read.

| Fact | Status |
| --- | --- |
| RADV's argument pass places set 0 at `s2` with `num_user_sgprs == 3` for a layout with one set and no push constants | PROVEN ON S926B |
| The prolog reads `s2` before `s_getpc_b64`'s result is consumed, so `s0`/`s1` being written is not a conflict | PROVEN ON S926B |
| A set pointer at any other SGPR is refused (`SGPU_CONFIG_REJECT_DESCRIPTOR_SGPR`) | PROVEN HOST ONLY |
| A second descriptor set is refused — the prolog has one `s_mov_b32` | PROVEN HOST ONLY |
| `num_user_sgprs` other than 3 is accepted as long as it still contains `s2`; RSRC2 `USER_SGPR` follows it | PROVEN HOST ONLY |
| `num_user_sgprs > 31` is refused: RSRC2 `USER_SGPR` is five bits and nothing emits `USER_SGPR_MSB` | INFERENCE, from `gfx10.json` |

**Why `s2` and not something else.** It is not a Quasar choice. RADV's
`radv_declare_shader_args` lays out the compute user SGPRs and, for this
pipeline layout, lands the set-0 pointer at index 2. Quasar's emitter was
written to match what RADV publishes. If RADV's layout changes, the gate
refuses rather than the emitter silently reading a different register.

---

## 3. Descriptor table

| Fact | Status |
| --- | --- |
| Slot `i` sits at table byte offset `i * 16` and loads into `s[4i:4i+3]` | PROVEN ON S926B (slots 0 and 1) |
| Slot order is `(set, binding)` ascending, so a slot is a function of the binding and not of instruction order | PROVEN HOST ONLY |
| Slot 0 is emitted last, because `s_load_dwordx4 s[0:3]` clobbers the table pointer in `s[0:1]` | PROVEN ON S926B |
| More than two slots | UNSUPPORTED (`SGPU_XIRP_MAX_RESOURCES == 2`) |
| A non-zero descriptor base offset (`desc.z`) | UNSUPPORTED — refused in lowering rather than dropped |

---

## 4. Launch values

RADV fills `radv_shader_info.cs.uses_thread_id[]`, `uses_block_id[]`,
`uses_local_invocation_idx` and `uses_grid_size` from the NIR. Quasar reports
`sgpu_shader_usage.reads_thread_id[]` / `reads_block_id[]` /
`reads_local_invocation_index` from the instructions it emitted.
`sgpu_abi_check_demand()` requires **exact equality in both directions**:

* a value the program reads but the host did not declare is not preloaded, so
  the program reads a stale register;
* a value the host declared but the program does not read means the lowering
  dropped part of the address computation — the failure mode that produces
  plausible but wrong results.

| Fact | Status |
| --- | --- |
| The proven kernel demands and reads exactly thread id X | PROVEN ON S926B |
| A 1×1×1 shader demands and reads nothing — NIR folds the invocation index to a constant, and both sides independently report no thread-id read | PROVEN ON S926B |
| Both mismatch directions are refused | PROVEN HOST ONLY |
| A shader reading `gl_WorkGroupID.x` receives TGID.x in s3 when the measured three-user-SGPR layout is used | PROVEN ON S926B — eight-workgroup grid, RSRC2=0x86 |
| Workgroup ID Y/Z or TGID.x under another user-SGPR layout is refused | PROVEN HOST ONLY |
| A shader reading `gl_NumWorkGroups` is refused: the grid size arrives in user SGPRs and would change the layout above | INFERENCE |

---

## 5. Workgroup and wave

Wave size and workgroup size are **not** the same thing and are checked
separately.

| Fact | Status |
| --- | --- |
| wave64 | PROVEN ON S926B |
| wave32 | UNSUPPORTED — refused (`SGPU_CONFIG_REJECT_WAVE_SIZE`); no Quasar program has ever run at 32 lanes |
| Program and pipeline disagreeing about wave size is refused | PROVEN ON S926B — RADV picks wave32 for a workgroup of 32 or fewer invocations, and the install fails closed. Asking for `requiredSubgroupSize = 32` on a 64×1×1 block also fails closed, so the check follows the wave and not the block. |
| 1×1×1, 32×1×1, 64×1×1, 128×1×1, 256×1×1, 512×1×1, 1024×1×1 all execute correctly with every lane checked | PROVEN ON S926B (2026-09-20-radv-quasar-abi-01) |
| `v0` carries the workgroup-relative invocation index across every wave of a multi-wave workgroup, not the index within the wave | PROVEN ON S926B — 1024×1×1 is 16 wave64 waves and all 1024 lanes read the right slot |
| Blocks of 32 or fewer invocations need `VK_EXT_subgroup_size_control` with `requiredSubgroupSize = 64`; without it RADV's wave32 choice is refused | PROVEN ON S926B |
| `8×8×1` local extent | PROVEN ON S926B — X/Y arrive packed in v0, `TIDIG_COMP_CNT=1`, all 64 outputs checked |
| Other Y extents or Z extent > 1 | UNSUPPORTED — delivery/extraction has not been measured; refused rather than approximated |
| More than 1024 invocations per workgroup | UNSUPPORTED |
| Grid of 8 workgroups in X | PROVEN ON S926B — TGID.x from s3, outputs 1..8, matches ACO |
| Multi-workgroup Y/Z | UNSUPPORTED — TGID.y/z not measured or emitted |

The old fixed-`v1` clash was removed by the allocator. Remaining dimensional
limits now reflect missing measurements and emitters, not a reserved VGPR.

---

## 6. Launch configuration (`ac_shader_config`)

Derived in `sgpu_compute_config_derive()`. Three input classes:

**From the emitted program** (`struct sgpu_shader_usage`, filled by the
encoder from the instructions it emitted, not from any kernel's shape):

| Field | How |
| --- | --- |
| `num_vgprs` | allocator high-water mark, including materialised local/TGID values and addresses |
| `num_sgprs` | `max(s2, s[4*(slots-1)+3]) + 1` |
| `lds_bytes`, `scratch_bytes_per_wave` | always 0; non-zero is refused |
| `exec_bytes` | offset just past `s_endpgm` |
| `reads_thread_id[]`, `reads_block_id[]` | which launch values the emitted instructions consume |

**From the pipeline** (`struct sgpu_abi_layout`): `user_sgpr_count`,
`descriptor_set_sgpr[]`, `block_size[]`, `wave_size`.

**From the part** (`struct sgpu_config_profile`, `sgpu_config_profile_xclipse940`):
`float_mode`, `dx10_clamp`, `ieee_mode`, `wgp_mode`, `mem_ordered`,
`fwd_progress`, `rsrc3_image_op`, the VGPR granule and the instruction
prefetch parameters.

### Per-bit derivation of the three launched words

`COMPUTE_PGM_RSRC1` and `RSRC2` follow `src/amd/registers/gfx10.json`;
`RSRC3` follows `src/amd/registers/gfx11.json`. That split is the concrete
consequence of the 940 being a GFX11 shader core on a GFX10_3 command
processor.

**RSRC1 = 0x002c0000**

| Field | Bits | Value | Origin |
| --- | --- | --- | --- |
| `VGPRS` | 5:0 | 0 | `(num_vgprs - 1) / 4` = `(2-1)/4`, wave64 granule |
| `SGPRS` | 9:6 | 0 | ignored on GFX10+; RADV also leaves it zero |
| `PRIORITY` | 11:10 | 0 | architecture default |
| `FLOAT_MODE` | 19:12 | 0xc0 | profile |
| `PRIV` | 20 | 0 | — |
| `DX10_CLAMP` | 21 | 1 | profile |
| `IEEE_MODE` | 23 | 0 | profile |
| `WGP_MODE` | 29 | 0 | profile (CU mode) |
| `MEM_ORDERED` | 30 | 0 | profile — **RADV would set 1** for a GFX10_3 part |
| `FWD_PROGRESS` | 31 | 0 | — |

**RSRC2 = 0x00000006** for the original local-X kernel; **0x00000086** when
the program reads TGID.x.

| Field | Bits | Value | Origin |
| --- | --- | --- | --- |
| `SCRATCH_EN` | 0 | 0 | program uses no scratch |
| `USER_SGPR` | 5:1 | 3 | pipeline layout |
| `TRAP_PRESENT` | 6 | 0 | pipeline |
| `TGID_X/Y/Z_EN` | 9:7 | 0 normally; X=1 for TGID.x | program usage; TGID.x measured in s3 |
| `TG_SIZE_EN` | 10 | 0 | program reads no local invocation index |
| `TIDIG_COMP_CNT` | 12:11 | 0 | program reads only `v0` |
| `LDS_SIZE` | 23:15 | 0 | program uses no LDS |

**RSRC3 = 0x80000030** (GFX11 layout)

| Field | Bits | Value | Origin |
| --- | --- | --- | --- |
| `SHARED_VGPR_CNT` | 3:0 | 0 | no shared VGPRs |
| `INST_PREF_SIZE` | 9:4 | 3 | `DIV_ROUND_UP(align(exec_bytes + 3*64, 128), 128)` for `exec_bytes = 72` — RADV's own `ac_get_instr_prefetch_size()` with `instr_prefetch_distance = 3` |
| `TRAP_ON_START/END` | 11:10 | 0 | — |
| `IMAGE_OP` | 31 | 1 | profile — **RADV never sets this bit** |

So `0x80000030` was never opaque: 0x30 is `INST_PREF_SIZE=3`, computed by the
same formula RADV uses, and bit 31 is the one genuinely part-specific bit.

`quasar/tests/test_config.c` asserts this derivation reproduces all three
words exactly, separately asserts that changing `num_vgprs`,
`user_sgpr_count` or `exec_bytes` moves the corresponding field, and checks
that TGID.x yields `RSRC2=0x00000086`. A device grid of eight workgroups
validated the s3 preload, the enable bit and the resulting addresses.

### Why not `radv_postprocess_binary_config()`

RADV already has this function and it is the right one for an ACO binary. It
is not used here, deliberately:

* it keys on `gfx_level`, which for the 940 is `GFX10_3` (the part is
  identified as `CHIP_VANGOGH`), so it would set `MEM_ORDERED = 1` where the
  device launched with 0;
* it emits `INST_PREF_SIZE` only for `gfx_level >= GFX11`, so `RSRC3` would
  come out 0 instead of `0x30`;
* it never sets `IMAGE_OP`.

It is also never reached by the install path: it is called from
`radv_shader_nir_to_asm()`, which Quasar bypasses. That is why the first
install's hardcoded words survived to the device at all.

| Fact | Status |
| --- | --- |
| The derivation reproduces the three launched words | PROVEN ON S926B — the rebuilt ICD emits `config=derived` and the same `0x002c0000 / 0x00000006 / 0x80000030`, with the same program digest `0x712c88d204ca0b4a` |
| `INST_PREF_SIZE` derived for an `exec_bytes` other than 72 | PROVEN ON S926B — a 1×1×1 shader emits `exec_size=64`, `num_vgprs=1` and `RSRC3 = 0x80000020` (`INST_PREF_SIZE = 2`) and executes correctly. This is the case a fixed configuration could not have produced. |
| `MEM_ORDERED = 0` is correct for the 940 rather than an accident of the capture | NOT PROVEN — the cache instrumentation shows ACO launching the same shader with `RSRC1 = 0x402c0001` (`MEM_ORDERED = 1`) and `RSRC3 = 0`, also correctly. Both configurations work for this shader, so neither bit is shown to be required. |
| `IMAGE_OP = 1` is required rather than merely harmless | NOT PROVEN — same measurement: ACO leaves it clear and the shader still runs |

---

## 7. Cache key

The first install set `skip_shaders_cache` whenever `RADV_QUASAR_INSTALL` was
on. That prevented an ACO entry from masking a Quasar one, but it disabled
caching entirely and still left two Quasar builds with different ABI or
codegen versions sharing a key.

The overlay now mixes a backend identity into `pipeline->base.blake3` after
`radv_compute_pipeline_hash()`:

* whether Quasar install mode is active — it is an environment switch inside
  one ICD, so nothing else in the key distinguishes the two backends;
* `SGPU_ABI_VERSION` — bumped when the prolog, the SGPR assignment or the
  descriptor table layout changes;
* `SGPU_CODEGEN_VERSION` — bumped when the encoder can emit different bytes
  for the same input;
* `sgpu_config_profile_digest()` — so a profile change invalidates every entry
  built under the old one.

The shader, its specialization constants, the pipeline layout and the
workgroup size are already in `radv_compute_pipeline_hash()` through the
SPIR-V and the stage key, so they are not repeated.

One level down, `radv_shader_create()` keys on
`_mesa_blake3_compute(binary, binary->total_size)` — content-addressed, so a
Quasar binary and an ACO binary can never collide there. That level was
already safe and is unchanged.

`struct sgpu_cache_key` in `sgpu_config.h` is the standalone statement of
everything that must be in a key; `test_config.c` walks it word by word and
asserts every field moves the digest.

To make the behaviour observable, a cache hit now logs which binary came back.
Without it "the result was still correct" cannot distinguish a Quasar entry
from an ACO entry, because both compile this shader correctly. The first
executable word is the discriminator: `0xb080400a` (`s_version 0x400a`) for
Quasar, `0xb0038000` for ACO.

| Fact | Status |
| --- | --- |
| Every field of `struct sgpu_cache_key` changes the digest | PROVEN HOST ONLY |
| A profile change changes the profile digest | PROVEN HOST ONLY |
| An ACO entry in the cache does not satisfy a Quasar lookup | PROVEN ON S926B — Quasar recompiles with an ACO entry present |
| A Quasar entry does not satisfy an ACO lookup | PROVEN ON S926B — with both entries present, ACO gets `compiler=aco exec_size=48` |
| A Quasar entry is inserted, found again and executes correctly | PROVEN ON S926B — `compiler=quasar exec_size=72 rsrc3=0x80000030`, 64/64 correct |
| Two different shaders do not share an entry | PROVEN ON S926B — 64×1×1, 128×1×1 and 1×1×1 each compiled once and then hit their own entry, with their own `exec_size`/`RSRC3` |

---

## 8. Fail-closed behaviour

Every rejection returns `-ENOTSUP` with a named reason from
`enum sgpu_config_reject`, logs `program_installed=0 aco_compiled=0
fail_closed=1 reason="..."`, and makes `vkCreateComputePipelines` fail. ACO is
never entered for a shader Quasar was asked to install. The reasons are:

```
wave size other than 64                      program and pipeline wave size disagree
workgroup larger than the device limit       workgroup uses Y or Z
thread id Y/Z clashes with a scratch VGPR    program needs workgroup Y/Z or flat local id
user SGPR count out of range                 program clobbers a user SGPR
descriptor set pointer in an unexpected SGPR more VGPRs than the field encodes
LDS requested, no LDS allocation is emitted  scratch requested, no ring bound
host and emitter disagree about the launch values the shader reads
```

A further cross-check sits between the encoder and RADV: the encoder reports
`exec_bytes`, and the overlay verifies the word immediately before it is
`s_endpgm` (`0xbfb00000`). If the two disagree the install fails closed rather
than uploading a program whose length RADV would then get wrong.

---

## 9. Checking the overlay without a Mesa build

`quasar/scripts/check-radv-overlay.sh <radv-src-with-overlay> [cc]` extracts
the guarded Quasar block straight out of the applied patch, compiles it under
`-Wall -Wextra -Werror` against declared RADV/Mesa types, and runs the gate on
the layout the SM-S926B launched with. It catches a wrong RADV field name in
seconds instead of after a 900-action Android build — it found
`radv_shader_info.scratch_bytes_per_wave`, which does not exist, on its first
run. It is a type and logic check, not a substitute for the device run.
