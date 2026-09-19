/* Address arithmetic on the SM-S926B, in three stages.
 *
 * Scope is deliberately narrow: the only ALU opcode emitted is
 * v_add_nc_u32, the one this backend already has hardware evidence for. The
 * new part is its operand encoding — the VGPR form of src0 (0x100 + n) and a
 * vdst other than v0 — plus taking a buffer address from a register, which
 * the captured form-B load kernel already does. No shift or multiply opcode
 * is invented, and no resource beyond the two already proven bindings is
 * introduced.
 *
 *   Stage 1  B[16] = local_id_x * {2,4}
 *            Proves the VGPR operand form with a constant store address, so
 *            nothing about addressing is in play yet. Predictions are exact:
 *            with the highest lane winning a shared address (established by
 *            2026-09-19-dispatch-01), local_size 4 must give 6 and 12.
 *
 *   Stage 2  B[id] = id, every lane to its own slot
 *            Now the store address comes from a register. The guard scan
 *            counts the lanes and every slot is read back, so this no longer
 *            depends on who wins a race.
 *
 *   Stage 3  B[id] = A[id] + 1
 *            Both accesses register-addressed, across the two bindings.
 */
#include "sgpu_program.h"
#include "sgpu_submit_multi.h"
#include "sgpu_xir_prog.h"
#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WORDS = SGPU_ADD_PROGRAM_BYTES / 4 };
enum { RES_A = 0, RES_B = 1, RES_COUNT = 2 };
enum { PROBE_INDEX = 16 };

static uint32_t program[WORDS];
static unsigned passed, failed;

static const struct sgpu_xirp_profile profile = {
    .store_byte_offset = true, .second_descriptor = true, .local_id_x = true,
    .scale_address = true, .vaddr_addressing = true,
};

static struct sgpu_xirp_bindings two_bindings(void)
{
    struct sgpu_xirp_bindings b;
    memset(&b, 0, sizeof(b));
    b.resource[0].binding = 0;
    b.resource[0].bytes = SGPU_XIRP_PROFILE_RESOURCE_BYTES;
    b.resource[1].binding = 1;
    b.resource[1].bytes = SGPU_XIRP_PROFILE_RESOURCE_BYTES;
    b.count = 2;
    return b;
}

/* Print the emitted image and refuse to run anything containing a word this
 * backend has no evidence for. A cheap tripwire against invented opcodes. */
static int publish(const char *name, const struct sgpu_xirp_program *xir)
{
    struct sgpu_xirp_bindings bindings = two_bindings();
    unsigned len = 0;
    memset(program, 0xa5, sizeof(program));
    int rc = sgpu_xirp_encode_profile(xir, &bindings, &profile, program, sizeof(program));
    if (rc) { printf("case=%s stage=encode rc=%d\n", name, rc); return rc; }
    while (len < 32 && program[len] != 0xbfb00000u) len++;
    printf("case=%s words", name);
    for (unsigned i = 0; i <= len && i < 32; i++) printf(" %08x", program[i]);
    printf("\n");
    for (unsigned i = 0; i <= len && i < 32; i++) {
        const uint32_t w = program[i];
        /* VOP2 v_add_nc_u32 is the only ALU opcode allowed through. */
        const bool vop2 = (w >> 25) == 0x25u;
        const bool known = vop2 || w == 0xb080400a || w == 0xbf840003 || w == 0xbe804780 ||
            w == 0xbe800002 || w == 0xbf89fc07 || w == 0xbf8903f7 || w == 0xbfb00000 ||
            (w & 0xfffff000u) == 0xf4080000u || (w & 0xff000000u) == 0xf8000000u ||
            (w & 0xfffff000u) == 0xe0500000u || (w & 0xfffff000u) == 0xe0684000u ||
            (w & 0xff000000u) == 0x80000000u;
        if (!known) {
            printf("case=%s UNEXPECTED_WORD offset=0x%x value=%08x\n", name, i * 4, w);
            return -EINVAL;
        }
    }
    return 0;
}

static bool healthy(const struct sgpu_submit_multi_result *r, int rc)
{
    return !rc && r->cs.called && !r->cs.raw && !r->cs.error && r->wait.called &&
           !r->wait.raw && !r->wait.error && !r->wait_status && r->fence_completed &&
           r->readback_valid && !r->bad_guards && r->after.state_valid &&
           !r->after.hangs && !r->after.reset && !r->after.flags &&
           !r->after.state2_flags && !r->after.fault_count;
}

static void fail_closed(void)
{
    struct sgpu_xirp_bindings bindings = two_bindings();
    struct sgpu_xirp_profile no_scale = profile, no_vaddr = profile;
    struct sgpu_xirp_program xir;
    static uint32_t scratch[WORDS];
    unsigned bad = 0, checks = 0;
    no_scale.scale_address = false;
    no_vaddr.vaddr_addressing = false;
    if (!sgpu_xirp_build_scaled_id(2, 0, 1, 64, &xir)) {
        checks++;
        if (sgpu_xirp_encode_profile(&xir, &bindings, &no_scale, scratch, sizeof(scratch))
            != -ENOTSUP) bad++;
    }
    if (!sgpu_xirp_build_lane_index(0, 1, &xir)) {
        checks++;
        if (sgpu_xirp_encode_profile(&xir, &bindings, &no_vaddr, scratch, sizeof(scratch))
            != -ENOTSUP) bad++;
    }
    if (!sgpu_xirp_build_scaled_id(3, 0, 1, 64, &xir)) {
        checks++;
        if (!sgpu_xirp_encode_profile(&xir, &bindings, &profile, scratch, sizeof(scratch)))
            bad++;
    }
    if (!sgpu_xirp_build_lane_add(0, 0, 1, 0, 0, &xir)) {
        checks++;
        if (!sgpu_xirp_encode_profile(&xir, &bindings, &profile, scratch, sizeof(scratch)))
            bad++;
    }
    printf("address_fail_closed=%s violations=%u checks=%u\n", bad ? "FAIL" : "PASS",
           bad, checks);
    if (bad || checks != 4) failed++; else passed++;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 2) return 2;
    errno = 0;
    char *end = NULL;
    unsigned long parsed = strtoul(argv[1], &end, 0);
    if (errno || !end || *end || parsed > UINT32_MAX) return 2;
    const uint32_t seed = (uint32_t)parsed;
    struct sgpu_xirp_program xir;

    fail_closed();
    if (sgpu_xirp_build_scaled_id(2, 0, 1, PROBE_INDEX * 4, &xir)) return 1;
    if (publish("bootstrap", &xir)) return 1;

    struct sgpu_submit_multi_request request = {
        .program = program, .program_bytes = sizeof(program),
        .program_va = 0x100240000ull, .descriptor_va = 0x100050000ull,
        .resource_count = RES_COUNT, .slot_count = 2,
        .slot_resource = {RES_A, RES_B}, .log = stdout,
    };
    static const uint64_t vas[RES_COUNT] = {0x300080000ull, 0x300180000ull};
    for (unsigned i = 0; i < RES_COUNT; i++) {
        request.resource[i].va = vas[i];
        request.resource[i].bytes = SGPU_SUBMIT_MULTI_RESOURCE_BYTES;
    }
    struct sgpu_submit_multi *s = NULL;
    struct sgpu_submit_multi_result result;
    int rc = sgpu_submit_multi_open(&request, &s, &result);
    printf("multi_open rc=%d\n", rc);
    if (rc) return 1;

    /* ---- Stage 1: VGPR operand form, constant store address ---- */
    static const struct { uint32_t scale, local, expect; } scaled[] = {
        {2, 1, 0}, {2, 2, 2}, {2, 4, 6}, {2, 64, 126},
        {4, 1, 0}, {4, 2, 4}, {4, 4, 12}, {4, 64, 252},
    };
    for (unsigned k = 0; k < sizeof(scaled) / sizeof(scaled[0]); k++) {
        const uint32_t local[3] = {scaled[k].local, 1, 1}, grid[3] = {1, 1, 1};
        struct sgpu_submit_multi_check check = {RES_B, PROBE_INDEX, scaled[k].expect,
                                                false, false, 0, 0, 0};
        char name[48];
        snprintf(name, sizeof(name), "scale%u_local%u", scaled[k].scale, scaled[k].local);
        if (sgpu_xirp_build_scaled_id(scaled[k].scale, 0, 1, PROBE_INDEX * 4, &xir) ||
            publish(name, &xir)) { failed++; goto done; }
        if ((rc = sgpu_submit_multi_set_program(s, program, sizeof(program)))) goto done;
        if ((rc = sgpu_submit_multi_set_geometry(s, local, grid))) goto done;
        /* Park the probe on a value no correct answer can equal. */
        if ((rc = sgpu_submit_multi_seed(s, RES_B, PROBE_INDEX, 0xdead0000u + k))) goto done;
        rc = sgpu_submit_multi_step(s, &check, &result);
        const bool ok = healthy(&result, rc) && result.readback == scaled[k].expect &&
                        result.total_changed == 1;
        printf("case=%s gpu=%s rc=%d local=%u expected=%u readback=%u changed=[%u,%u]"
               " guards=%u faults=%u\n", name, ok ? "PASS" : "FAIL", rc, scaled[k].local,
               scaled[k].expect, result.readback, result.changed_words[0],
               result.changed_words[1], result.bad_guards, result.after.fault_count);
        if (ok) passed++; else { failed++; goto done; }
    }

    /* ---- Stage 2: every lane writes its own slot ---- */
    static const uint32_t lanes[] = {1, 2, 4, 8, 32, 64};
    for (unsigned k = 0; k < sizeof(lanes) / sizeof(lanes[0]); k++) {
        const uint32_t n = lanes[k];
        const uint32_t local[3] = {n, 1, 1}, grid[3] = {1, 1, 1};
        struct sgpu_submit_multi_check check = {RES_B, 0, 0, false, false, 0, n, n};
        char name[48];
        snprintf(name, sizeof(name), "lane_index_%u", n);
        if (sgpu_xirp_build_lane_index(0, 1, &xir) || publish(name, &xir)) {
            failed++; goto done;
        }
        if ((rc = sgpu_submit_multi_set_program(s, program, sizeof(program)))) goto done;
        if ((rc = sgpu_submit_multi_set_geometry(s, local, grid))) goto done;
        for (uint32_t i = 0; i < n; i++)
            if ((rc = sgpu_submit_multi_seed(s, RES_B, i, 0xb0000000u + i))) goto done;
        rc = sgpu_submit_multi_step(s, &check, &result);
        bool ok = healthy(&result, rc) && result.total_changed == n;
        unsigned wrong = 0;
        for (uint32_t i = 0; i < n && ok; i++) {
            uint32_t got = 0;
            if (sgpu_submit_multi_peek(s, RES_B, i, &got) || got != i) {
                if (wrong < 4)
                    printf("case=%s slot=%u got=%08x want=%08x\n", name, i, got, i);
                wrong++;
            }
        }
        ok = ok && !wrong;
        printf("case=%s gpu=%s rc=%d lanes=%u changed=%u wrong_slots=%u guards=%u"
               " faults=%u\n", name, ok ? "PASS" : "FAIL", rc, n, result.total_changed,
               wrong, result.bad_guards, result.after.fault_count);
        if (ok) passed++; else { failed++; goto done; }
    }

    /* Negative control on the register-addressed store. */
    {
        struct sgpu_submit_multi_check check = {RES_B, 0, 0, true, false, 0, 4, 0};
        const uint32_t local[3] = {4, 1, 1}, grid[3] = {1, 1, 1};
        if ((rc = sgpu_submit_multi_set_geometry(s, local, grid))) goto done;
        rc = sgpu_submit_multi_step(s, &check, &result);
        const bool ok = healthy(&result, rc) && result.total_changed == 0;
        printf("case=lane_index_control gpu=%s rc=%d changed=%u\n", ok ? "PASS" : "FAIL",
               rc, result.total_changed);
        if (ok) passed++; else { failed++; goto done; }
    }

    /* ---- Stage 3: B[id] = A[id] + 1 ---- */
    for (unsigned k = 0; k < sizeof(lanes) / sizeof(lanes[0]); k++) {
        const uint32_t n = lanes[k];
        const uint32_t local[3] = {n, 1, 1}, grid[3] = {1, 1, 1};
        struct sgpu_submit_multi_check check = {RES_B, 0, seed, false, false, 0, n, n};
        char name[48];
        snprintf(name, sizeof(name), "lane_add_%u", n);
        if (sgpu_xirp_build_lane_add(0, 0, 1, 0, 1, &xir) || publish(name, &xir)) {
            failed++; goto done;
        }
        if ((rc = sgpu_submit_multi_set_program(s, program, sizeof(program)))) goto done;
        if ((rc = sgpu_submit_multi_set_geometry(s, local, grid))) goto done;
        /* Distinct input per lane, so a wrong index cannot pass by accident. */
        for (uint32_t i = 0; i < n; i++)
            if ((rc = sgpu_submit_multi_seed(s, RES_A, i, seed + i * 0x1111u))) goto done;
        for (uint32_t i = 0; i < n; i++)
            if ((rc = sgpu_submit_multi_seed(s, RES_B, i, 0xc0000000u + i))) goto done;
        check.expected = seed + 1u;
        rc = sgpu_submit_multi_step(s, &check, &result);
        bool ok = healthy(&result, rc) && result.total_changed == n;
        unsigned wrong = 0;
        for (uint32_t i = 0; i < n && ok; i++) {
            uint32_t got = 0, want = seed + i * 0x1111u + 1u;
            if (sgpu_submit_multi_peek(s, RES_B, i, &got) || got != want) {
                if (wrong < 4)
                    printf("case=%s slot=%u got=%08x want=%08x\n", name, i, got, want);
                wrong++;
            }
        }
        /* A must be untouched: the load side must not be writing. */
        const bool a_clean = result.changed_words[RES_A] == 0;
        ok = ok && !wrong && a_clean;
        printf("case=%s gpu=%s rc=%d lanes=%u changed=[%u,%u] wrong_slots=%u"
               " a_clean=%u guards=%u faults=%u\n", name, ok ? "PASS" : "FAIL", rc, n,
               result.changed_words[0], result.changed_words[1], wrong, a_clean,
               result.bad_guards, result.after.fault_count);
        if (ok) passed++; else { failed++; goto done; }
    }

    /* Regression: the constant-offset programs must still behave. */
    {
        const uint32_t local[3] = {1, 1, 1}, grid[3] = {1, 1, 1};
        struct sgpu_submit_multi_check check = {RES_B, PROBE_INDEX, seed + 1, false,
                                                false, 0, 0, 0};
        if (sgpu_xirp_build(0, 0, 0, true, 1, 0, 1, PROBE_INDEX * 4, &xir) ||
            publish("regression_add1", &xir)) { failed++; goto done; }
        if ((rc = sgpu_submit_multi_set_program(s, program, sizeof(program)))) goto done;
        if ((rc = sgpu_submit_multi_set_geometry(s, local, grid))) goto done;
        if ((rc = sgpu_submit_multi_seed(s, RES_A, 0, seed))) goto done;
        rc = sgpu_submit_multi_step(s, &check, &result);
        const bool ok = healthy(&result, rc) && result.readback == seed + 1 &&
                        result.total_changed == 1;
        printf("case=regression_add1 gpu=%s rc=%d expected=%08x readback=%08x changed=%u\n",
               ok ? "PASS" : "FAIL", rc, seed + 1, result.readback, result.total_changed);
        if (ok) passed++; else failed++;
    }

done:;
    int closed = sgpu_submit_multi_close(s, &result);
    printf("address_summary pass=%u fail=%u\n", passed, failed);
    if (failed || closed || !result.fd_closed) return 1;
    puts("address_gpu=PASS");
    return 0;
}
