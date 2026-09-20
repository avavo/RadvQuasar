#include "sgpu_config.h"
#include <errno.h>
#include <string.h>

/* Field placement, taken from the audited Mesa register database rather than
 * restated from memory:
 *   COMPUTE_PGM_RSRC1/RSRC2  src/amd/registers/gfx10.json
 *   COMPUTE_PGM_RSRC3        src/amd/registers/gfx11.json
 * The 940 uses the GFX11 RSRC3 layout even though RADV classifies the part as
 * GFX10_3; that split is the whole reason this composer exists instead of a
 * call into radv_postprocess_binary_config(), which would emit MEM_ORDERED=1
 * and an all-zero RSRC3 for a GFX10_3 part. */
#define FIELD(value, lo, hi) (((uint32_t)(value) & ((hi) - (lo) == 31 ? 0xffffffffu \
                                                   : ((1u << ((hi) - (lo) + 1)) - 1u))) << (lo))

/* RSRC1 */
#define RSRC1_VGPRS(x)        FIELD(x, 0, 5)
#define RSRC1_SGPRS(x)        FIELD(x, 6, 9)
#define RSRC1_PRIORITY(x)     FIELD(x, 10, 11)
#define RSRC1_FLOAT_MODE(x)   FIELD(x, 12, 19)
#define RSRC1_PRIV(x)         FIELD(x, 20, 20)
#define RSRC1_DX10_CLAMP(x)   FIELD(x, 21, 21)
#define RSRC1_IEEE_MODE(x)    FIELD(x, 23, 23)
#define RSRC1_FP16_OVFL(x)    FIELD(x, 26, 26)
#define RSRC1_WGP_MODE(x)     FIELD(x, 29, 29)
#define RSRC1_MEM_ORDERED(x)  FIELD(x, 30, 30)
#define RSRC1_FWD_PROGRESS(x) FIELD(x, 31, 31)

/* RSRC2 */
#define RSRC2_SCRATCH_EN(x)     FIELD(x, 0, 0)
#define RSRC2_USER_SGPR(x)      FIELD(x, 1, 5)
#define RSRC2_TRAP_PRESENT(x)   FIELD(x, 6, 6)
#define RSRC2_TGID_X_EN(x)      FIELD(x, 7, 7)
#define RSRC2_TGID_Y_EN(x)      FIELD(x, 8, 8)
#define RSRC2_TGID_Z_EN(x)      FIELD(x, 9, 9)
#define RSRC2_TG_SIZE_EN(x)     FIELD(x, 10, 10)
#define RSRC2_TIDIG_COMP_CNT(x) FIELD(x, 11, 12)
#define RSRC2_LDS_SIZE(x)       FIELD(x, 15, 23)

/* RSRC3, GFX11 layout */
#define RSRC3_SHARED_VGPR_CNT(x) FIELD(x, 0, 3)
#define RSRC3_INST_PREF_SIZE(x)  FIELD(x, 4, 9)
#define RSRC3_IMAGE_OP(x)        FIELD(x, 31, 31)

const struct sgpu_config_profile sgpu_config_profile_xclipse940 = {
    /* FLOAT_MODE 0xc0 = FP_ROUND nearest-even for both, FP_DENORM allow for
     * 16/64 bit and flush for 32 bit -- the same value ac_binary.c's
     * ac_shader_binary_config_start() installs and the value the SM-S926B
     * launched with. */
    .float_mode = 0xc0,
    .dx10_clamp = true,
    .ieee_mode = false,
    .wgp_mode = false,
    /* The installed RSRC1 has MEM_ORDERED clear.  RADV would set it for any
     * GFX10..GFX11_7 part, so this is a deliberate 940 deviation and not an
     * omission: the launched value is the authority. */
    .mem_ordered = false,
    .fwd_progress = false,
    /* RADV never sets IMAGE_OP.  The 940's launched RSRC3 has it set; it is
     * carried here as a named profile bit rather than inside a magic word. */
    .rsrc3_image_op = true,
    .vgpr_granule_wave64 = 4,
    .vgpr_granule_wave32 = 8,
    .instr_prefetch_distance = 3,
    .instr_prefetch_align = 128,
    .instr_prefetch_max = 63,
    /* Vulkan maxComputeWorkGroupInvocations as the 940 reports it. */
    .max_workgroup_invocations = 1024,
    /* RSRC2 USER_SGPR is five bits; GFX10 adds a sixth in USER_SGPR_MSB,
     * which nothing here emits, so 31 is the hard ceiling. */
    .max_user_sgprs = 31,
};

const char *
sgpu_config_reject_string(enum sgpu_config_reject reason)
{
    switch (reason) {
    case SGPU_CONFIG_OK: return "ok";
    case SGPU_CONFIG_REJECT_WAVE_SIZE: return "wave size other than 64";
    case SGPU_CONFIG_REJECT_WAVE_MISMATCH: return "program and pipeline wave size disagree";
    case SGPU_CONFIG_REJECT_BLOCK_SIZE: return "workgroup larger than the device limit";
    case SGPU_CONFIG_REJECT_BLOCK_YZ: return "workgroup uses Y or Z";
    case SGPU_CONFIG_REJECT_THREAD_ID_CLASH: return "thread id Y/Z clashes with a scratch VGPR";
    case SGPU_CONFIG_REJECT_BLOCK_ID: return "program needs workgroup Y/Z or flat local id";
    case SGPU_CONFIG_REJECT_USER_SGPRS: return "user SGPR count out of range";
    case SGPU_CONFIG_REJECT_USER_SGPR_OVERLAP: return "program clobbers a user SGPR";
    case SGPU_CONFIG_REJECT_DESCRIPTOR_SGPR: return "descriptor set pointer in an unexpected SGPR";
    case SGPU_CONFIG_REJECT_VGPRS: return "more VGPRs than the allocation field encodes";
    case SGPU_CONFIG_REJECT_LDS: return "LDS requested, no LDS allocation is emitted";
    case SGPU_CONFIG_REJECT_SCRATCH: return "scratch requested, no scratch ring is bound";
    case SGPU_CONFIG_REJECT_LAUNCH_MISMATCH:
        return "host and emitter disagree about the launch values the shader reads";
    }
    return "unknown";
}

int
sgpu_abi_check_demand(const struct sgpu_launch_demand *demand,
                      const struct sgpu_shader_usage *usage,
                      enum sgpu_config_reject *reason)
{
    enum sgpu_config_reject local = SGPU_CONFIG_OK;
    unsigned i;

    if (!reason) reason = &local;
    *reason = SGPU_CONFIG_OK;
    if (!demand || !usage) return -EINVAL;

    for (i = 0; i < 3; i++) {
        if (demand->thread_id[i] != usage->reads_thread_id[i] ||
            demand->block_id[i] != usage->reads_block_id[i]) {
            *reason = SGPU_CONFIG_REJECT_LAUNCH_MISMATCH;
            return -ENOTSUP;
        }
    }
    if (demand->local_invocation_index != usage->reads_local_invocation_index) {
        *reason = SGPU_CONFIG_REJECT_LAUNCH_MISMATCH;
        return -ENOTSUP;
    }
    /* The grid size is delivered in user SGPRs, so a shader that reads it
     * changes the user SGPR layout the prolog assumes.  Nothing emits that
     * read, so any demand for it is a mismatch. */
    if (demand->grid_size) {
        *reason = SGPU_CONFIG_REJECT_LAUNCH_MISMATCH;
        return -ENOTSUP;
    }
    return 0;
}

static uint32_t
align_up(uint32_t value, uint32_t alignment)
{
    return alignment ? ((value + alignment - 1u) / alignment) * alignment : value;
}

/* Identical arithmetic to ac_get_instr_prefetch_size() + the GFX11 branch of
 * ac_align_shader_binary_for_prefetch().  Reproduced rather than called so the
 * host regression can run without linking Mesa; the test pins the value
 * against the launched RSRC3. */
static uint8_t
inst_pref_size(const struct sgpu_config_profile *p, uint32_t exec_bytes)
{
    uint32_t size = exec_bytes;
    uint32_t blocks;
    if (p->instr_prefetch_distance)
        size = align_up(size + (uint32_t)p->instr_prefetch_distance * 64u,
                        p->instr_prefetch_align);
    blocks = (size + 127u) / 128u;
    return (uint8_t)(blocks > p->instr_prefetch_max ? p->instr_prefetch_max : blocks);
}

int
sgpu_abi_check_layout(const struct sgpu_abi_layout *layout,
                      const struct sgpu_shader_usage *usage,
                      const struct sgpu_config_profile *profile,
                      enum sgpu_config_reject *reason)
{
    enum sgpu_config_reject local = SGPU_CONFIG_OK;
    unsigned set;
    uint32_t invocations;

    if (!reason) reason = &local;
    *reason = SGPU_CONFIG_OK;
    if (!layout || !usage || !profile) return -EINVAL;

    /* Wave size.  The pipeline picks it and the emitted code has to agree:
     * every executed Quasar program assumes 64 lanes per wave. */
    if (usage->wave_size != 64u) { *reason = SGPU_CONFIG_REJECT_WAVE_SIZE; return -ENOTSUP; }
    if (layout->wave_size != usage->wave_size) {
        *reason = SGPU_CONFIG_REJECT_WAVE_MISMATCH;
        return -ENOTSUP;
    }

    /* Workgroup. Xclipse 940 follows the GFX11 packed local-id ABI: X/Y are
     * read from v0 even when TIDIG_COMP_CNT=1. The allocator may therefore
     * reuse v1 after extracting Y. Z extraction is not implemented yet. */
    invocations = layout->block_size[0] * layout->block_size[1] * layout->block_size[2];
    if (!layout->block_size[0] || !layout->block_size[1] || !layout->block_size[2] ||
        !invocations || invocations > profile->max_workgroup_invocations) {
        *reason = SGPU_CONFIG_REJECT_BLOCK_SIZE;
        return -ENOTSUP;
    }
    if (layout->block_size[2] != 1u) {
        *reason = SGPU_CONFIG_REJECT_BLOCK_YZ;
        return -ENOTSUP;
    }
    if (usage->reads_thread_id[2]) {
        *reason = SGPU_CONFIG_REJECT_THREAD_ID_CLASH;
        return -ENOTSUP;
    }
    /* TGID.x is now copied from the measured s3 launch location before the
     * descriptor prolog overwrites s[0:3]. Y/Z and TG_SIZE still have no
     * emitter. */
    if (usage->reads_block_id[1] || usage->reads_block_id[2] ||
        usage->reads_local_invocation_index) {
        *reason = SGPU_CONFIG_REJECT_BLOCK_ID;
        return -ENOTSUP;
    }

    /* User SGPRs.  The prolog reads the set-0 pointer from s2, so the layout
     * has to place at least three. */
    if (!layout->user_sgpr_count || layout->user_sgpr_count > profile->max_user_sgprs) {
        *reason = SGPU_CONFIG_REJECT_USER_SGPRS;
        return -ENOTSUP;
    }
    /* The encoder's measured TGID copy is v_mov_b32 ..., s3.  RADV appends
     * system SGPRs after user SGPRs, so this is valid only for the observed
     * three-user-SGPR layout. */
    if (usage->reads_block_id[0] && layout->user_sgpr_count != 3u) {
        *reason = SGPU_CONFIG_REJECT_USER_SGPRS;
        return -ENOTSUP;
    }

    /* The prolog writes s0/s1 (s_getpc_b64) and every s[4i:4i+3] quad it
     * loads a descriptor into.  A user SGPR the program still needs must not
     * be inside that range.  s2 is read into s0 before anything clobbers it,
     * which is why the set-0 pointer may sit at index 2 even though the
     * program writes s0..s3. */
    for (set = 0; set < SGPU_CONFIG_MAX_SETS; set++) {
        const int8_t sgpr = layout->descriptor_set_sgpr[set];
        if (sgpr < 0) continue;
        if (sgpr != SGPU_ABI_DESCRIPTOR_SGPR) {
            *reason = SGPU_CONFIG_REJECT_DESCRIPTOR_SGPR;
            return -ENOTSUP;
        }
        if ((uint8_t)sgpr >= layout->user_sgpr_count) {
            *reason = SGPU_CONFIG_REJECT_USER_SGPR_OVERLAP;
            return -ENOTSUP;
        }
    }

    /* Resources the emitter has no code for. */
    if (usage->lds_bytes || layout->lds_bytes) { *reason = SGPU_CONFIG_REJECT_LDS; return -ENOTSUP; }
    if (usage->scratch_bytes_per_wave || layout->scratch_enabled) {
        *reason = SGPU_CONFIG_REJECT_SCRATCH;
        return -ENOTSUP;
    }
    return 0;
}

int
sgpu_compute_config_derive(const struct sgpu_shader_usage *usage,
                           const struct sgpu_abi_layout *layout,
                           const struct sgpu_config_profile *profile,
                           struct sgpu_compute_config *out,
                           enum sgpu_config_reject *reason)
{
    enum sgpu_config_reject local = SGPU_CONFIG_OK;
    struct sgpu_compute_config cfg;
    uint32_t granule, vgpr_field;
    int rc;

    if (!reason) reason = &local;
    *reason = SGPU_CONFIG_OK;
    if (!usage || !layout || !profile || !out) return -EINVAL;

    rc = sgpu_abi_check_layout(layout, usage, profile, reason);
    if (rc) return rc;

    if (!usage->num_vgprs) { *reason = SGPU_CONFIG_REJECT_VGPRS; return -EINVAL; }

    memset(&cfg, 0, sizeof(cfg));
    cfg.num_vgprs = usage->num_vgprs;
    cfg.num_sgprs = usage->num_sgprs;
    cfg.lds_bytes = 0;
    cfg.scratch_bytes_per_wave = 0;
    cfg.wave_size = usage->wave_size;
    cfg.user_sgpr_count = layout->user_sgpr_count;
    cfg.tidig_comp_cnt = usage->reads_thread_id[2] ? 2u : usage->reads_thread_id[1] ? 1u : 0u;
    cfg.tgid_en[0] = usage->reads_block_id[0];
    cfg.tgid_en[1] = usage->reads_block_id[1];
    cfg.tgid_en[2] = usage->reads_block_id[2];
    cfg.tg_size_en = usage->reads_local_invocation_index;
    cfg.scratch_en = false;
    cfg.float_mode = profile->float_mode;
    cfg.inst_pref_size = inst_pref_size(profile, usage->exec_bytes);

    /* RSRC1.  Same VGPRS arithmetic RADV uses: (num_vgprs - 1) / granule. */
    granule = usage->wave_size == 32u ? profile->vgpr_granule_wave32
                                      : profile->vgpr_granule_wave64;
    vgpr_field = (uint32_t)(usage->num_vgprs - 1u) / granule;
    if (vgpr_field > 0x3fu) { *reason = SGPU_CONFIG_REJECT_VGPRS; return -ENOTSUP; }
    cfg.rsrc1 = RSRC1_VGPRS(vgpr_field) |
                /* SGPRS is ignored on GFX10+; the allocation is fixed. Left
                 * at zero deliberately, exactly as RADV leaves it. */
                RSRC1_SGPRS(0) |
                RSRC1_PRIORITY(0) |
                RSRC1_FLOAT_MODE(profile->float_mode) |
                RSRC1_PRIV(0) |
                RSRC1_DX10_CLAMP(profile->dx10_clamp) |
                RSRC1_IEEE_MODE(profile->ieee_mode) |
                RSRC1_FP16_OVFL(0) |
                RSRC1_WGP_MODE(profile->wgp_mode) |
                RSRC1_MEM_ORDERED(profile->mem_ordered) |
                RSRC1_FWD_PROGRESS(profile->fwd_progress);

    /* RSRC2. */
    cfg.rsrc2 = RSRC2_SCRATCH_EN(0) |
                RSRC2_USER_SGPR(layout->user_sgpr_count) |
                RSRC2_TRAP_PRESENT(layout->trap_present) |
                RSRC2_TGID_X_EN(cfg.tgid_en[0]) |
                RSRC2_TGID_Y_EN(cfg.tgid_en[1]) |
                RSRC2_TGID_Z_EN(cfg.tgid_en[2]) |
                RSRC2_TG_SIZE_EN(cfg.tg_size_en) |
                RSRC2_TIDIG_COMP_CNT(cfg.tidig_comp_cnt) |
                RSRC2_LDS_SIZE(0);

    /* RSRC3, GFX11 layout. */
    cfg.rsrc3 = RSRC3_SHARED_VGPR_CNT(0) |
                RSRC3_INST_PREF_SIZE(cfg.inst_pref_size) |
                RSRC3_IMAGE_OP(profile->rsrc3_image_op);

    *out = cfg;
    return 0;
}

/* ---------------------------------------------------------------------- */

static uint64_t
fnv1a(uint64_t h, const void *data, size_t bytes)
{
    const unsigned char *p = data;
    size_t i;
    for (i = 0; i < bytes; i++) {
        h ^= p[i];
        h *= 1099511628211ull;
    }
    return h;
}

static uint64_t
fnv1a_u32(uint64_t h, uint32_t value)
{
    unsigned char buf[4];
    buf[0] = (unsigned char)(value & 0xffu);
    buf[1] = (unsigned char)((value >> 8) & 0xffu);
    buf[2] = (unsigned char)((value >> 16) & 0xffu);
    buf[3] = (unsigned char)((value >> 24) & 0xffu);
    return fnv1a(h, buf, sizeof(buf));
}

uint32_t
sgpu_config_profile_digest(const struct sgpu_config_profile *profile)
{
    uint64_t h = 1469598103934665603ull;
    if (!profile) return 0;
    h = fnv1a_u32(h, profile->float_mode);
    h = fnv1a_u32(h, (uint32_t)profile->dx10_clamp);
    h = fnv1a_u32(h, (uint32_t)profile->ieee_mode);
    h = fnv1a_u32(h, (uint32_t)profile->wgp_mode);
    h = fnv1a_u32(h, (uint32_t)profile->mem_ordered);
    h = fnv1a_u32(h, (uint32_t)profile->fwd_progress);
    h = fnv1a_u32(h, (uint32_t)profile->rsrc3_image_op);
    h = fnv1a_u32(h, profile->vgpr_granule_wave64);
    h = fnv1a_u32(h, profile->vgpr_granule_wave32);
    h = fnv1a_u32(h, profile->instr_prefetch_distance);
    h = fnv1a_u32(h, profile->instr_prefetch_align);
    h = fnv1a_u32(h, profile->instr_prefetch_max);
    h = fnv1a_u32(h, profile->max_workgroup_invocations);
    h = fnv1a_u32(h, profile->max_user_sgprs);
    return (uint32_t)(h ^ (h >> 32));
}

uint64_t
sgpu_cache_key_digest(const struct sgpu_cache_key *key)
{
    uint64_t h = 1469598103934665603ull;
    unsigned i;
    if (!key) return 0;
    h = fnv1a_u32(h, key->abi_version);
    h = fnv1a_u32(h, key->codegen_version);
    h = fnv1a_u32(h, key->profile_digest);
    h = fnv1a_u32(h, key->stage);
    for (i = 0; i < 3; i++) h = fnv1a_u32(h, key->block_size[i]);
    h = fnv1a_u32(h, key->wave_size);
    h = fnv1a_u32(h, key->user_sgpr_count);
    h = fnv1a_u32(h, key->descriptor_sgprs);
    h = fnv1a_u32(h, key->resource_digest);
    h = fnv1a_u32(h, key->program_digest);
    h = fnv1a_u32(h, key->options_digest);
    return h;
}
