#ifndef SGPU_CONFIG_H
#define SGPU_CONFIG_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Derivation of the compute launch configuration (COMPUTE_PGM_RSRC1/2/3) for a
 * Quasar-emitted program, replacing the three fixed words the first installed
 * kernel used.
 *
 * The first RADV install run reported RSRC1=0x002c0000, RSRC2=0x00000006 and
 * RSRC3=0x80000030 and treated them as an opaque capture.  They are not
 * opaque.  Decoded against the register field tables in the audited Mesa tree
 * (src/amd/registers/gfx10.json for RSRC1/RSRC2, gfx11.json for RSRC3 -- the
 * 940 is a GFX11 shader core on a GFX10_3 command processor, see
 * isa/xclipse-940-decode.md) every bit has a named origin:
 *
 *   RSRC1 0x002c0000
 *     VGPRS[5:0]        0     <- (num_vgprs - 1) / 4, the program uses v0,v1
 *     SGPRS[9:0]        0     <- ignored on GFX10+, allocation is fixed
 *     PRIORITY[11:10]   0
 *     FLOAT_MODE[19:12] 0xc0  <- profile
 *     PRIV[20]          0
 *     DX10_CLAMP[21]    1     <- profile
 *     IEEE_MODE[23]     0     <- profile
 *     WGP_MODE[29]      0     <- profile (CU mode)
 *     MEM_ORDERED[30]   0     <- profile; RADV would set 1 for GFX10_3
 *     FWD_PROGRESS[31]  0
 *
 *   RSRC2 0x00000006
 *     SCRATCH_EN[0]       0   <- program uses no scratch
 *     USER_SGPR[5:1]      3   <- ABI layout: the pipeline's user SGPR count
 *     TRAP_PRESENT[6]     0
 *     TGID_X/Y/Z_EN[9:7]  0   <- program reads no workgroup id
 *     TG_SIZE_EN[10]      0   <- program reads no local invocation index
 *     TIDIG_COMP_CNT[12:11] 0 <- program reads only v0 (thread id X)
 *     LDS_SIZE[23:15]     0   <- program uses no LDS
 *
 *   RSRC3 0x80000030  (GFX11 field layout)
 *     SHARED_VGPR_CNT[3:0] 0
 *     INST_PREF_SIZE[9:4]  3  <- RADV's own formula: for exec_size=72 and the
 *                                GFX10+ prefetch distance of 3,
 *                                DIV_ROUND_UP(align(72 + 3*64, 128), 128) = 3
 *     TRAP_ON_START/END    0
 *     IMAGE_OP[31]         1  <- profile; RADV never sets this bit
 *
 * So exactly three inputs exist: what the emitted program uses, what the
 * pipeline/workgroup contributes, and a small named set of Xclipse 940
 * profile constants.  Nothing here is a constant "because the first kernel
 * had it"; the regression in tests/test_config.c asserts that this derivation
 * reproduces the three installed words bit for bit.
 */

#define SGPU_CONFIG_MAX_SETS 8u

/* ---------------------------------------------------------------------- */
/* 1. What the emitted program itself requires.                            */
/* ---------------------------------------------------------------------- */

struct sgpu_shader_usage {
    /* Register high-water marks, counted from the instructions the encoder
     * actually emitted, not from the shape of any particular kernel. */
    uint16_t num_vgprs;
    uint16_t num_sgprs;
    uint32_t lds_bytes;
    uint32_t scratch_bytes_per_wave;
    uint32_t wave_size;   /* 64: the only size any Quasar program has run at */
    /* Launch values the program reads.  v0/v1/v2 carry thread id X/Y/Z when
     * TIDIG_COMP_CNT selects them, so reading v1 as anything else is only
     * legal while reads_thread_id[1] is false. */
    bool reads_thread_id[3];
    bool reads_block_id[3];
    bool reads_local_invocation_index;
    /* Bytes from the program start up to and including s_endpgm. */
    uint32_t exec_bytes;
    /* Descriptor table slots the program loads, i.e. how many s[4i:4i+3]
     * quads it occupies.  Informational; num_sgprs already covers it. */
    uint8_t descriptor_slots;
};

/* ---------------------------------------------------------------------- */
/* 2. What the pipeline and the workgroup contribute.                      */
/* ---------------------------------------------------------------------- */

struct sgpu_abi_layout {
    /* Number of user SGPRs the runtime preloads, s0..s(user_sgpr_count-1). */
    uint8_t user_sgpr_count;
    /* SGPR index holding each descriptor set pointer, or -1 when the set is
     * not bound.  This is the contract RADV's argument pass publishes in
     * args.user_sgprs_locs.descriptor_sets[set].sgpr_idx. */
    int8_t descriptor_set_sgpr[SGPU_CONFIG_MAX_SETS];
    uint32_t block_size[3];
    uint32_t wave_size;
    bool scratch_enabled;
    bool trap_present;
    uint32_t lds_bytes;
};

/* ---------------------------------------------------------------------- */
/* 3. Xclipse 940 profile constants.                                       */
/* ---------------------------------------------------------------------- */

/* Every field here is a value the SM-S926B has actually launched with.  They
 * are grouped so a future part can differ from the 940 without any of the
 * derivation above changing. */
struct sgpu_config_profile {
    uint8_t float_mode;          /* RSRC1 FLOAT_MODE[19:12] */
    bool dx10_clamp;
    bool ieee_mode;
    bool wgp_mode;
    bool mem_ordered;
    bool fwd_progress;
    bool rsrc3_image_op;         /* RSRC3 IMAGE_OP[31] */
    /* VGPR allocation granularity, used as (num_vgprs - 1) / granule.  4 for
     * wave64 and 8 for wave32 on GFX10+; only wave64 has run. */
    uint8_t vgpr_granule_wave64;
    uint8_t vgpr_granule_wave32;
    /* INST_PREF_SIZE inputs, identical to RADV's own computation. */
    uint8_t instr_prefetch_distance;
    uint32_t instr_prefetch_align;
    uint8_t instr_prefetch_max;
    /* Hardware limits used by the fail-closed checks below. */
    uint32_t max_workgroup_invocations;
    uint32_t max_user_sgprs;
};

/* The measured SM-S926B / Xclipse 940 profile. */
extern const struct sgpu_config_profile sgpu_config_profile_xclipse940;

/* ---------------------------------------------------------------------- */
/* Result                                                                  */
/* ---------------------------------------------------------------------- */

struct sgpu_compute_config {
    /* Decoded fields, so a caller can check one without re-parsing a word. */
    uint16_t num_vgprs, num_sgprs;
    uint32_t lds_bytes, scratch_bytes_per_wave;
    uint32_t wave_size;
    uint8_t user_sgpr_count;
    uint8_t tidig_comp_cnt;
    bool tgid_en[3];
    bool tg_size_en;
    bool scratch_en;
    uint8_t inst_pref_size;
    uint8_t float_mode;
    /* Composed registers. */
    uint32_t rsrc1, rsrc2, rsrc3;
};

/* Reasons a configuration is refused.  Returned negated as an errno-style
 * code by sgpu_compute_config_derive(); the string form is for logs. */
enum sgpu_config_reject {
    SGPU_CONFIG_OK = 0,
    SGPU_CONFIG_REJECT_WAVE_SIZE,          /* wave size other than 64        */
    SGPU_CONFIG_REJECT_WAVE_MISMATCH,      /* program and pipeline disagree  */
    SGPU_CONFIG_REJECT_BLOCK_SIZE,         /* workgroup exceeds the limit    */
    SGPU_CONFIG_REJECT_BLOCK_YZ,           /* needs thread id Y/Z            */
    SGPU_CONFIG_REJECT_THREAD_ID_CLASH,    /* v1/v2 wanted for two things    */
    SGPU_CONFIG_REJECT_BLOCK_ID,           /* needs a workgroup id           */
    SGPU_CONFIG_REJECT_USER_SGPRS,         /* user SGPR count out of range   */
    SGPU_CONFIG_REJECT_USER_SGPR_OVERLAP,  /* program clobbers a user SGPR   */
    SGPU_CONFIG_REJECT_DESCRIPTOR_SGPR,    /* set pointer not where expected */
    SGPU_CONFIG_REJECT_VGPRS,              /* too many VGPRs for the field   */
    SGPU_CONFIG_REJECT_LDS,                /* LDS requested, none supported  */
    SGPU_CONFIG_REJECT_SCRATCH,            /* scratch requested, unsupported */
    SGPU_CONFIG_REJECT_LAUNCH_MISMATCH,    /* host and emitter disagree      */
};

const char *sgpu_config_reject_string(enum sgpu_config_reject reason);

/* Derive the launch configuration.  Returns 0 and fills *out, or a negative
 * errno with *reason set and *out untouched.  -ENOTSUP means the shape is
 * outside what Quasar can launch; -EINVAL means the inputs are malformed. */
int sgpu_compute_config_derive(const struct sgpu_shader_usage *usage,
                               const struct sgpu_abi_layout *layout,
                               const struct sgpu_config_profile *profile,
                               struct sgpu_compute_config *out,
                               enum sgpu_config_reject *reason);

/* ---------------------------------------------------------------------- */
/* ABI contract                                                            */
/* ---------------------------------------------------------------------- */

/* The user SGPR layout the emitted code assumes.  The encoder's prolog is
 *
 *   s_getpc_b64 s[0:1]      ; high half of the descriptor table address
 *   s_mov_b32   s0, s2      ; low half from the set pointer in s2
 *   s_load_dwordx4 s[4i:4i+3], s[0:1], i*16
 *
 * so the contract is exactly: "the pointer to descriptor set `set` is in SGPR
 * `sgpr`".  sgpu_abi_descriptor_sgpr() states where the emitter puts it and
 * sgpu_abi_check_layout() refuses any layout that does not match, instead of
 * the open-coded if-chain the first install used. */

/* The SGPR the emitted prolog reads the set-0 pointer from. */
#define SGPU_ABI_DESCRIPTOR_SGPR 2

/* The descriptor table slot a (set, binding) resolves to lives at table byte
 * offset slot * 16 and is loaded into s[4*slot : 4*slot+3]. */
#define SGPU_ABI_DESCRIPTOR_STRIDE 16u
#define SGPU_ABI_SLOT_SGPR_BASE(slot) (4u * (slot))

/* Bumped whenever the generated prolog, the SGPR assignment or the descriptor
 * table layout changes.  It is part of the shader cache key so a binary built
 * under one contract can never be reused under another. */
#define SGPU_ABI_VERSION 2u

/* Bumped whenever the instruction encoder can produce different bytes for the
 * same input.  Also part of the cache key. */
#define SGPU_CODEGEN_VERSION 2u

int sgpu_abi_check_layout(const struct sgpu_abi_layout *layout,
                          const struct sgpu_shader_usage *usage,
                          const struct sgpu_config_profile *profile,
                          enum sgpu_config_reject *reason);

/* What the host driver's own shader-info pass concluded the shader consumes.
 * RADV fills radv_shader_info.cs.uses_thread_id / uses_block_id /
 * uses_local_invocation_idx / uses_grid_size straight from the NIR, entirely
 * independently of Quasar's lowering.  The two must agree exactly:
 *
 *   - a launch value the program reads but the host did not declare is not
 *     preloaded by the hardware, so the program reads a stale register;
 *   - a launch value the host declared but the program does not read means
 *     the lowering dropped part of the address computation, which is the one
 *     failure mode that produces plausible-looking wrong results.
 *
 * Neither direction is tolerated.  This is the cross-check that makes the ABI
 * a contract between two independent derivations rather than an assumption. */
struct sgpu_launch_demand {
    bool thread_id[3];
    bool block_id[3];
    bool local_invocation_index;
    bool grid_size;
};

int sgpu_abi_check_demand(const struct sgpu_launch_demand *demand,
                          const struct sgpu_shader_usage *usage,
                          enum sgpu_config_reject *reason);

/* ---------------------------------------------------------------------- */
/* Cache key                                                               */
/* ---------------------------------------------------------------------- */

/* Everything that changes the emitted bytes or the launch configuration.  A
 * cache key that omits any of these lets two different shaders share one
 * binary; tests/test_config.c pins that each field changes the digest. */
struct sgpu_cache_key {
    uint32_t abi_version;
    uint32_t codegen_version;
    uint32_t profile_digest;    /* the profile constants above              */
    uint32_t stage;             /* mesa_shader_stage                        */
    uint32_t block_size[3];
    uint32_t wave_size;
    uint32_t user_sgpr_count;
    uint32_t descriptor_sgprs;  /* packed set -> sgpr assignment            */
    uint32_t resource_digest;   /* (set, binding, bytes) of every resource  */
    uint32_t program_digest;    /* the lowered XIR, before encoding         */
    uint32_t options_digest;    /* caller-supplied shader options           */
};

/* 64-bit FNV-1a over the key, in declaration order.  Stable across builds:
 * the test pins the digest of a fixed key. */
uint64_t sgpu_cache_key_digest(const struct sgpu_cache_key *key);

/* Digest of the profile constants, so a profile change invalidates cache
 * entries built under the old one. */
uint32_t sgpu_config_profile_digest(const struct sgpu_config_profile *profile);

#endif
