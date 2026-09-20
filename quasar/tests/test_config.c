/* Launch-configuration derivation and cache key.
 *
 * The anchor of this file is that the derivation in sgpu_config.c reproduces,
 * bit for bit, the three words the SM-S926B actually launched with in
 * data/devices/SM-S926B/2026-09-19-radv-quasar-install-01:
 *
 *     RSRC1 = 0x002c0000   RSRC2 = 0x00000006   RSRC3 = 0x80000030
 *
 * and that it reaches them from the emitted program plus the pipeline layout
 * plus named profile constants -- not by carrying the words themselves.  Every
 * other case here changes one input and asserts the word moves the way the
 * field table says it should.
 */
#include "sgpu_config.h"
#include "sgpu_xir_prog.h"
#include "sgpu_program.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned positives, negatives;

#define CHECK(cond, ...)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);               \
            fprintf(stderr, __VA_ARGS__);                                      \
            fprintf(stderr, "\n");                                             \
            exit(1);                                                           \
        }                                                                      \
        positives++;                                                           \
    } while (0)

#define REJECT(rc, reason, want, ...)                                          \
    do {                                                                       \
        if ((rc) != -ENOTSUP || (reason) != (want)) {                          \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);               \
            fprintf(stderr, __VA_ARGS__);                                      \
            fprintf(stderr, " rc=%d reason=%s\n", (rc),                        \
                    sgpu_config_reject_string(reason));                        \
            exit(1);                                                           \
        }                                                                      \
        negatives++;                                                           \
    } while (0)

#include <errno.h>

/* The installed kernel: B[id] = A[id] + 1 over two set-0 SSBOs. */
static void
proven_program(struct sgpu_xirp_program *prog, struct sgpu_xirp_bindings *bind)
{
    int rc = sgpu_xirp_build_lane_add(0, 0, 1, 0, 1, prog);
    if (rc) { fprintf(stderr, "build_lane_add rc=%d\n", rc); exit(1); }
    memset(bind, 0, sizeof(*bind));
    bind->resource[0].set = 0; bind->resource[0].binding = 0;
    bind->resource[0].bytes = SGPU_XIRP_PROFILE_RESOURCE_BYTES;
    bind->resource[1].set = 0; bind->resource[1].binding = 1;
    bind->resource[1].bytes = SGPU_XIRP_PROFILE_RESOURCE_BYTES;
    bind->count = 2;
}

/* The layout RADV's argument pass publishes for that pipeline. */
static void
proven_layout(struct sgpu_abi_layout *layout)
{
    unsigned i;
    memset(layout, 0, sizeof(*layout));
    layout->user_sgpr_count = 3;
    for (i = 0; i < SGPU_CONFIG_MAX_SETS; i++) layout->descriptor_set_sgpr[i] = -1;
    layout->descriptor_set_sgpr[0] = SGPU_ABI_DESCRIPTOR_SGPR;
    layout->block_size[0] = 64; layout->block_size[1] = 1; layout->block_size[2] = 1;
    layout->wave_size = 64;
}

static const struct sgpu_config_profile *P = &sgpu_config_profile_xclipse940;

int
main(void)
{
    struct sgpu_xirp_program prog;
    struct sgpu_xirp_bindings bind;
    struct sgpu_xirp_profile xprof = {
        .store_byte_offset = true, .second_descriptor = true,
        .local_id_x = true, .scale_address = true, .vaddr_addressing = true,
        .local_id_xy_8x8 = true, .workgroup_id_x = true,
    };
    struct sgpu_shader_usage usage;
    struct sgpu_abi_layout layout;
    struct sgpu_compute_config cfg;
    enum sgpu_config_reject reason;
    uint32_t *image = malloc(SGPU_ADD_PROGRAM_BYTES);
    int rc;

    if (!image) return 1;
    proven_program(&prog, &bind);
    proven_layout(&layout);

    /* --- the emitted program reports its own requirements --------------- */
    memset(&usage, 0xa5, sizeof(usage));
    rc = sgpu_xirp_encode_usage(&prog, &bind, &xprof, image, SGPU_ADD_PROGRAM_BYTES, &usage);
    CHECK(rc == 0, "encode_usage rc=%d", rc);
    CHECK(usage.num_vgprs == 2, "num_vgprs=%u, the program uses v0 and v1", usage.num_vgprs);
    CHECK(usage.num_sgprs == 8, "num_sgprs=%u, two descriptor slots occupy s0..s7",
          usage.num_sgprs);
    CHECK(usage.descriptor_slots == 2, "slots=%u", usage.descriptor_slots);
    CHECK(usage.lds_bytes == 0 && usage.scratch_bytes_per_wave == 0, "lds/scratch not zero");
    CHECK(usage.wave_size == 64, "wave=%u", usage.wave_size);
    CHECK(usage.reads_thread_id[0] && !usage.reads_thread_id[1] && !usage.reads_thread_id[2],
          "thread id reads %d%d%d", usage.reads_thread_id[0], usage.reads_thread_id[1],
          usage.reads_thread_id[2]);
    CHECK(!usage.reads_block_id[0] && !usage.reads_block_id[1] && !usage.reads_block_id[2],
          "program must not claim to read a workgroup id");
    /* exec_size the RADV install run reported. */
    CHECK(usage.exec_bytes == 72, "exec_bytes=%u, the install log reported exec_size=72",
          usage.exec_bytes);
    /* The reported executable prefix must end exactly at s_endpgm. */
    CHECK(image[usage.exec_bytes / 4 - 1] == 0xbfb00000u,
          "exec prefix does not end at s_endpgm (word %08x)",
          image[usage.exec_bytes / 4 - 1]);

    /* --- and the derivation reproduces the launched configuration ------- */
    rc = sgpu_compute_config_derive(&usage, &layout, P, &cfg, &reason);
    CHECK(rc == 0, "derive rc=%d reason=%s", rc, sgpu_config_reject_string(reason));
    CHECK(cfg.rsrc1 == 0x002c0000u, "rsrc1=0x%08x, launched 0x002c0000", cfg.rsrc1);
    CHECK(cfg.rsrc2 == 0x00000006u, "rsrc2=0x%08x, launched 0x00000006", cfg.rsrc2);
    CHECK(cfg.rsrc3 == 0x80000030u, "rsrc3=0x%08x, launched 0x80000030", cfg.rsrc3);
    CHECK(cfg.inst_pref_size == 3, "inst_pref_size=%u", cfg.inst_pref_size);
    CHECK(cfg.tidig_comp_cnt == 0, "tidig_comp_cnt=%u", cfg.tidig_comp_cnt);
    CHECK(cfg.user_sgpr_count == 3, "user_sgpr_count=%u", cfg.user_sgpr_count);

    /* 8x8x1 packed X/Y: two VGPRs after allocation and TIDIG_COMP_CNT=1. */
    {
        struct sgpu_xirp_program pxy;
        struct sgpu_shader_usage uxy;
        struct sgpu_abi_layout lxy = layout;
        struct sgpu_compute_config cxy;
        rc = sgpu_xirp_build_lane_add_xy8(0, 0, 1, 0, 1, &pxy);
        CHECK(rc == 0, "build xy8 rc=%d", rc);
        rc = sgpu_xirp_encode_usage(&pxy, &bind, &xprof, image,
                                    SGPU_ADD_PROGRAM_BYTES, &uxy);
        CHECK(rc == 0 && uxy.num_vgprs == 2 && uxy.exec_bytes == 92,
              "xy8 usage rc=%d vgprs=%u exec=%u", rc, uxy.num_vgprs, uxy.exec_bytes);
        CHECK(uxy.reads_thread_id[0] && uxy.reads_thread_id[1] &&
              !uxy.reads_thread_id[2], "xy8 thread ids %d%d%d",
              uxy.reads_thread_id[0], uxy.reads_thread_id[1], uxy.reads_thread_id[2]);
        lxy.block_size[0] = 8; lxy.block_size[1] = 8;
        rc = sgpu_compute_config_derive(&uxy, &lxy, P, &cxy, &reason);
        CHECK(rc == 0 && cxy.rsrc2 == 0x00000806u && cxy.rsrc3 == 0x80000030u,
              "xy8 config rc=%d rsrc2=%08x rsrc3=%08x", rc, cxy.rsrc2, cxy.rsrc3);
    }

    /* --- each field is derived, not carried ----------------------------- */

    /* One descriptor slot instead of two: fewer SGPRs, same RSRC words,
     * because SGPRS is ignored on GFX10+.  This is the check that would fail
     * if num_sgprs had been left at the first kernel's 8. */
    {
        struct sgpu_xirp_program p1;
        struct sgpu_xirp_bindings b1;
        struct sgpu_shader_usage u1;
        rc = sgpu_xirp_build(0, 0, 0, true, 1, 0, 0, 64, &p1);
        CHECK(rc == 0, "build single rc=%d", rc);
        memset(&b1, 0, sizeof(b1));
        b1.resource[0].bytes = SGPU_XIRP_PROFILE_RESOURCE_BYTES;
        b1.count = 1;
        rc = sgpu_xirp_encode_usage(&p1, &b1, &xprof, image, SGPU_ADD_PROGRAM_BYTES, &u1);
        CHECK(rc == 0, "encode single rc=%d", rc);
        CHECK(u1.num_sgprs == 4, "single-slot num_sgprs=%u, expected s0..s3", u1.num_sgprs);
        CHECK(u1.num_vgprs == 1, "single-slot num_vgprs=%u, no address register", u1.num_vgprs);
        CHECK(!u1.reads_thread_id[0], "constant-offset program reads no thread id");
        CHECK(u1.exec_bytes != usage.exec_bytes, "a shorter program must report a shorter prefix");
    }

    /* VGPR count moves the VGPRS field once it crosses the granule. */
    {
        struct sgpu_shader_usage u = usage;
        struct sgpu_compute_config c;
        u.num_vgprs = 5; /* (5-1)/4 = 1 */
        rc = sgpu_compute_config_derive(&u, &layout, P, &c, &reason);
        CHECK(rc == 0, "derive vgpr rc=%d", rc);
        CHECK((c.rsrc1 & 0x3fu) == 1, "VGPRS field=%u for 5 VGPRs", c.rsrc1 & 0x3fu);
        u.num_vgprs = 4; /* (4-1)/4 = 0 */
        rc = sgpu_compute_config_derive(&u, &layout, P, &c, &reason);
        CHECK(rc == 0 && (c.rsrc1 & 0x3fu) == 0, "VGPRS field for 4 VGPRs");
    }

    /* User SGPR count is a pipeline property and lands in RSRC2 USER_SGPR. */
    {
        struct sgpu_abi_layout l = layout;
        struct sgpu_compute_config c;
        l.user_sgpr_count = 5;
        rc = sgpu_compute_config_derive(&usage, &l, P, &c, &reason);
        CHECK(rc == 0, "derive user_sgpr rc=%d", rc);
        CHECK(c.rsrc2 == ((5u << 1)), "rsrc2=0x%08x for 5 user SGPRs", c.rsrc2);
    }

    /* Executable size is a shader property and lands in RSRC3 INST_PREF_SIZE.
     * 72 -> 3; a longer program must move it. */
    {
        struct sgpu_shader_usage u = usage;
        struct sgpu_compute_config c;
        u.exec_bytes = 512;
        rc = sgpu_compute_config_derive(&u, &layout, P, &c, &reason);
        CHECK(rc == 0, "derive prefetch rc=%d", rc);
        CHECK(((c.rsrc3 >> 4) & 0x3fu) == 6, "INST_PREF_SIZE=%u for exec_bytes=512",
              (c.rsrc3 >> 4) & 0x3fu);
        CHECK(c.rsrc3 != cfg.rsrc3, "a different program length must change RSRC3");
        /* And it saturates rather than overflowing its field. */
        u.exec_bytes = 1u << 20;
        rc = sgpu_compute_config_derive(&u, &layout, P, &c, &reason);
        CHECK(rc == 0 && ((c.rsrc3 >> 4) & 0x3fu) == 63, "INST_PREF_SIZE must clamp to 63");
    }

    /* Workgroup size is independent of wave size: 128x1x1 is two wave64
     * waves and changes neither RSRC1 nor RSRC2, because the program still
     * reads only v0.  This is what makes the config generic over block size
     * rather than pinned to the first kernel's 64. */
    {
        static const uint32_t sizes[] = {1, 32, 64, 128, 256, 1024};
        unsigned i;
        for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
            struct sgpu_abi_layout l = layout;
            struct sgpu_compute_config c;
            l.block_size[0] = sizes[i];
            rc = sgpu_compute_config_derive(&usage, &l, P, &c, &reason);
            CHECK(rc == 0, "block %ux1x1 rejected: %s", sizes[i],
                  sgpu_config_reject_string(reason));
            CHECK(c.rsrc1 == cfg.rsrc1 && c.rsrc2 == cfg.rsrc2 && c.rsrc3 == cfg.rsrc3,
                  "block %ux1x1 changed the launch config", sizes[i]);
        }
    }

    /* --- fail-closed ---------------------------------------------------- */

    /* GFX11 packed X/Y permits 8x8x1. Z remains fail-closed. */
    {
        struct sgpu_abi_layout l = layout;
        struct sgpu_compute_config c;
        l.block_size[0] = 8; l.block_size[1] = 8;
        rc = sgpu_compute_config_derive(&usage, &l, P, &c, &reason);
        CHECK(rc == 0, "8x8x1 rejected: %s", sgpu_config_reject_string(reason));
        l.block_size[1] = 1; l.block_size[2] = 4;
        rc = sgpu_compute_config_derive(&usage, &l, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_BLOCK_YZ, "8x1x4 must be refused");
    }
    /* Over the device limit. */
    {
        struct sgpu_abi_layout l = layout;
        struct sgpu_compute_config c;
        l.block_size[0] = 2048;
        rc = sgpu_compute_config_derive(&usage, &l, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_BLOCK_SIZE, "2048 invocations must be refused");
        l.block_size[0] = 0;
        rc = sgpu_compute_config_derive(&usage, &l, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_BLOCK_SIZE, "a zero block must be refused");
    }
    /* Reading packed Y selects TIDIG_COMP_CNT=1 without reserving v1. */
    {
        struct sgpu_shader_usage u = usage;
        struct sgpu_compute_config c;
        u.reads_thread_id[1] = true;
        rc = sgpu_compute_config_derive(&u, &layout, P, &c, &reason);
        CHECK(rc == 0 && c.tidig_comp_cnt == 1 && c.rsrc2 == 0x00000806,
              "packed Y config rc=%d rsrc2=0x%08x", rc, c.rsrc2);
    }
    /* The measured three-user-SGPR ABI places TGID.x in s3. */
    {
        struct sgpu_shader_usage u = usage;
        struct sgpu_compute_config c;
        u.reads_block_id[0] = true;
        rc = sgpu_compute_config_derive(&u, &layout, P, &c, &reason);
        CHECK(rc == 0 && c.tgid_en[0] && c.rsrc2 == 0x00000086,
              "TGID.x config rc=%d rsrc2=0x%08x", rc, c.rsrc2);
        u = usage;
        u.reads_block_id[1] = true;
        rc = sgpu_compute_config_derive(&u, &layout, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_BLOCK_ID, "workgroup id Y must be refused");
        u = usage;
        u.reads_block_id[2] = true;
        rc = sgpu_compute_config_derive(&u, &layout, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_BLOCK_ID, "workgroup id Z must be refused");
        u = usage;
        u.reads_local_invocation_index = true;
        rc = sgpu_compute_config_derive(&u, &layout, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_BLOCK_ID, "local invocation index must be refused");
        u = usage;
        u.reads_block_id[0] = true;
        {
            struct sgpu_abi_layout l = layout;
            l.user_sgpr_count = 4;
            rc = sgpu_compute_config_derive(&u, &l, P, &c, &reason);
            REJECT(rc, reason, SGPU_CONFIG_REJECT_USER_SGPRS,
                   "TGID.x outside the measured s3 layout must be refused");
        }
    }
    /* Wave32, and a pipeline/program wave size disagreement. */
    {
        struct sgpu_shader_usage u = usage;
        struct sgpu_abi_layout l = layout;
        struct sgpu_compute_config c;
        u.wave_size = 32; l.wave_size = 32;
        rc = sgpu_compute_config_derive(&u, &l, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_WAVE_SIZE, "wave32 must be refused");
        l = layout; l.wave_size = 32;
        rc = sgpu_compute_config_derive(&usage, &l, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_WAVE_MISMATCH, "wave mismatch must be refused");
    }
    /* The descriptor set pointer anywhere other than the SGPR the prolog
     * reads.  This is the check the first install open-coded. */
    {
        struct sgpu_abi_layout l = layout;
        struct sgpu_compute_config c;
        l.descriptor_set_sgpr[0] = 4;
        rc = sgpu_compute_config_derive(&usage, &l, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_DESCRIPTOR_SGPR, "set 0 outside s2 must be refused");
        l = layout;
        l.descriptor_set_sgpr[1] = 3;
        rc = sgpu_compute_config_derive(&usage, &l, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_DESCRIPTOR_SGPR, "a second set must be refused");
    }
    /* Too few user SGPRs to even contain s2. */
    {
        struct sgpu_abi_layout l = layout;
        struct sgpu_compute_config c;
        l.user_sgpr_count = 2;
        rc = sgpu_compute_config_derive(&usage, &l, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_USER_SGPR_OVERLAP,
               "s2 outside the user SGPR range must be refused");
        l.user_sgpr_count = 0;
        rc = sgpu_compute_config_derive(&usage, &l, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_USER_SGPRS, "zero user SGPRs must be refused");
        l.user_sgpr_count = 32;
        rc = sgpu_compute_config_derive(&usage, &l, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_USER_SGPRS, "32 user SGPRs overflow the field");
    }
    /* LDS and scratch. */
    {
        struct sgpu_shader_usage u = usage;
        struct sgpu_abi_layout l = layout;
        struct sgpu_compute_config c;
        u.lds_bytes = 1024;
        rc = sgpu_compute_config_derive(&u, &layout, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_LDS, "LDS must be refused");
        l.lds_bytes = 16;
        rc = sgpu_compute_config_derive(&usage, &l, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_LDS, "pipeline LDS must be refused");
        u = usage; u.scratch_bytes_per_wave = 256;
        rc = sgpu_compute_config_derive(&u, &layout, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_SCRATCH, "scratch must be refused");
        l = layout; l.scratch_enabled = true;
        rc = sgpu_compute_config_derive(&usage, &l, P, &c, &reason);
        REJECT(rc, reason, SGPU_CONFIG_REJECT_SCRATCH, "pipeline scratch must be refused");
    }
    /* Null arguments are -EINVAL, not a crash and not a silent default. */
    {
        struct sgpu_compute_config c;
        CHECK(sgpu_compute_config_derive(NULL, &layout, P, &c, &reason) == -EINVAL, "null usage");
        CHECK(sgpu_compute_config_derive(&usage, NULL, P, &c, &reason) == -EINVAL, "null layout");
        CHECK(sgpu_compute_config_derive(&usage, &layout, NULL, &c, &reason) == -EINVAL, "null profile");
        CHECK(sgpu_compute_config_derive(&usage, &layout, P, NULL, &reason) == -EINVAL, "null out");
    }

    /* --- host/emitter launch-value agreement ---------------------------- */
    {
        struct sgpu_launch_demand demand;
        unsigned i;
        memset(&demand, 0, sizeof(demand));
        demand.thread_id[0] = true;   /* what RADV concludes for the proven kernel */
        rc = sgpu_abi_check_demand(&demand, &usage, &reason);
        CHECK(rc == 0, "the proven kernel's demand must match: %s",
              sgpu_config_reject_string(reason));

        /* Host declares a launch value the program does not read: the lowering
         * dropped part of the address computation. */
        for (i = 0; i < 3; i++) {
            struct sgpu_launch_demand d = demand;
            d.block_id[i] = true;
            rc = sgpu_abi_check_demand(&d, &usage, &reason);
            REJECT(rc, reason, SGPU_CONFIG_REJECT_LAUNCH_MISMATCH,
                   "host block id %u unmatched must be refused", i);
        }
        {
            struct sgpu_launch_demand d = demand;
            d.thread_id[1] = true;
            rc = sgpu_abi_check_demand(&d, &usage, &reason);
            REJECT(rc, reason, SGPU_CONFIG_REJECT_LAUNCH_MISMATCH,
                   "host thread id Y unmatched must be refused");
            d = demand; d.local_invocation_index = true;
            rc = sgpu_abi_check_demand(&d, &usage, &reason);
            REJECT(rc, reason, SGPU_CONFIG_REJECT_LAUNCH_MISMATCH,
                   "host local invocation index unmatched must be refused");
            d = demand; d.grid_size = true;
            rc = sgpu_abi_check_demand(&d, &usage, &reason);
            REJECT(rc, reason, SGPU_CONFIG_REJECT_LAUNCH_MISMATCH,
                   "a grid-size read must be refused");
        }
        /* And the other direction: the program reads what the host did not
         * declare, so the hardware never preloaded it. */
        {
            struct sgpu_launch_demand d = demand;
            d.thread_id[0] = false;
            rc = sgpu_abi_check_demand(&d, &usage, &reason);
            REJECT(rc, reason, SGPU_CONFIG_REJECT_LAUNCH_MISMATCH,
                   "an undeclared thread id read must be refused");
        }
        /* A constant-offset program reads no launch value at all, and must
         * then be paired with a host demand that also reads none. */
        {
            struct sgpu_shader_usage u = usage;
            struct sgpu_launch_demand d;
            memset(&d, 0, sizeof(d));
            u.reads_thread_id[0] = false;
            rc = sgpu_abi_check_demand(&d, &u, &reason);
            CHECK(rc == 0, "a constant-offset program with no demand must pass");
            rc = sgpu_abi_check_demand(&demand, &u, &reason);
            REJECT(rc, reason, SGPU_CONFIG_REJECT_LAUNCH_MISMATCH,
                   "constant-offset program against a thread-id demand must be refused");
        }
        CHECK(sgpu_abi_check_demand(NULL, &usage, &reason) == -EINVAL, "null demand");
        CHECK(sgpu_abi_check_demand(&demand, NULL, &reason) == -EINVAL, "null usage");
    }

    /* --- cache key ------------------------------------------------------ */
    {
        struct sgpu_cache_key base;
        uint64_t d0;
        unsigned i;
        memset(&base, 0, sizeof(base));
        base.abi_version = SGPU_ABI_VERSION;
        base.codegen_version = SGPU_CODEGEN_VERSION;
        base.profile_digest = sgpu_config_profile_digest(P);
        base.stage = 5; /* MESA_SHADER_COMPUTE */
        base.block_size[0] = 64; base.block_size[1] = 1; base.block_size[2] = 1;
        base.wave_size = 64;
        base.user_sgpr_count = 3;
        base.descriptor_sgprs = 2;
        base.resource_digest = 0x11111111u;
        base.program_digest = 0x22222222u;
        base.options_digest = 0x33333333u;
        d0 = sgpu_cache_key_digest(&base);
        CHECK(d0 != 0, "digest must not be zero");
        CHECK(sgpu_cache_key_digest(&base) == d0, "digest must be stable");

        /* Every field must move the digest.  Walking the struct as words
         * catches a field added later and left out of the hash. */
        for (i = 0; i < sizeof(base) / sizeof(uint32_t); i++) {
            struct sgpu_cache_key k = base;
            uint32_t *w = (uint32_t *)&k;
            w[i] ^= 0x5a5a5a5au;
            CHECK(sgpu_cache_key_digest(&k) != d0,
                  "cache key word %u does not affect the digest", i);
        }

        /* The concrete confusion this prevents: two shaders that differ only
         * in workgroup size, or only in resource layout, must not collide. */
        {
            struct sgpu_cache_key k = base;
            k.block_size[0] = 128;
            CHECK(sgpu_cache_key_digest(&k) != d0, "block size must change the key");
            k = base; k.resource_digest ^= 1u;
            CHECK(sgpu_cache_key_digest(&k) != d0, "resource layout must change the key");
            k = base; k.abi_version++;
            CHECK(sgpu_cache_key_digest(&k) != d0, "ABI version must change the key");
            k = base; k.codegen_version++;
            CHECK(sgpu_cache_key_digest(&k) != d0, "codegen version must change the key");
        }
        /* A profile change invalidates every entry built under the old one. */
        {
            struct sgpu_config_profile alt = *P;
            alt.mem_ordered = !alt.mem_ordered;
            CHECK(sgpu_config_profile_digest(&alt) != sgpu_config_profile_digest(P),
                  "a profile change must change the profile digest");
        }
    }

    free(image);
    printf("config_unit=PASS positives=%u negatives=%u launched_config_reproduced=1 gpu_tested=0\n",
           positives, negatives);
    return 0;
}
