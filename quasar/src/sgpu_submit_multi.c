#define _GNU_SOURCE
#define BIT(n) (1u << (n))
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <sgpu_drm.h>
#include <soc15d.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include "sgpu_memory.h"
#include "sgpu_submit_multi.h"

/* Multi-resource DRM submission.
 *
 * The ioctl helpers below are deliberately duplicated from sgpu_submit.c
 * rather than factored out of it: the legacy path carries every GPU-proven
 * regression and must stay byte-identical while this path is unproven. Fold
 * them together once this file has its own device evidence.
 */
enum { BO_BYTES = SGPU_SUBMIT_MULTI_RESOURCE_BYTES, IB_DWORDS = 256, TARGET = 16 };
#include "sgpu_submit_ib.h"
static const uint32_t sentinel = 0xcafedead;
#define MAX_BO (SGPU_SUBMIT_MULTI_MAX_RESOURCES + 3u)

struct buffer { uint32_t handle, bytes; uint64_t va; volatile uint32_t *cpu; bool mapped; };

struct sgpu_submit_multi {
    int fd;
    uint32_t context, list, steps;
    uint64_t seqno, program_va, descriptor_va;
    unsigned resource_count, slot_count, bo_count;
    unsigned slot_resource[SGPU_SUBMIT_MULTI_MAX_SLOTS];
    struct buffer bo[MAX_BO];
    uint32_t local[3], grid[3];
    FILE *log;
    bool pending, failed;
    uint32_t baseline[SGPU_SUBMIT_MULTI_MAX_RESOURCES][BO_BYTES / 4];
};

static int call_recorded(FILE *log, int fd, const char *name, unsigned long request,
                         void *arg, struct sgpu_ioctl_result *record)
{
    errno = 0;
    int raw = ioctl(fd, request, arg), error = errno;
    fprintf(log, "op=%s request=0x%lx raw=%d errno=%d\n", name, request, raw, error);
    if (record) *record = (struct sgpu_ioctl_result){.called = true, .raw = raw, .error = error};
    return raw < 0 ? (error ? -error : -EIO) : 0;
}

static int call(FILE *log, int fd, const char *name, unsigned long request, void *arg)
{
    return call_recorded(log, fd, name, request, arg, NULL);
}

static int query(FILE *log, int fd, uint32_t type, void *out, uint32_t size)
{
    struct drm_amdgpu_info q = {.query = type, .return_size = size,
                                .return_pointer = (uintptr_t)out};
    return call(log, fd, "INFO", DRM_IOCTL_AMDGPU_INFO, &q);
}

static int state(FILE *log, int fd, uint32_t context, const char *phase,
                 struct sgpu_context_result *result)
{
    fprintf(log, "state_phase=%s context=%u\n", phase, context);
    union drm_amdgpu_ctx q = {.in = {.op = AMDGPU_CTX_OP_QUERY_STATE, .ctx_id = context}};
    int rc = call(log, fd, "CTX_STATE", DRM_IOCTL_AMDGPU_CTX, &q);
    if (!rc) {
        result->state_valid = true; result->hangs = q.out.state.hangs;
        result->reset = q.out.state.reset_status; result->flags = q.out.state.flags;
        fprintf(log, "hangs=%u reset=%u flags=0x%" PRIx64 "\n", q.out.state.hangs,
                q.out.state.reset_status, (uint64_t)q.out.state.flags);
        if (q.out.state.hangs || q.out.state.reset_status) rc = -EIO;
    }
    q = (union drm_amdgpu_ctx){.in = {.op = AMDGPU_CTX_OP_QUERY_STATE2, .ctx_id = context}};
    int r = call(log, fd, "CTX_STATE2", DRM_IOCTL_AMDGPU_CTX, &q);
    if (!r) {
        result->state2_valid = true; result->state2_flags = q.out.state.flags;
        fprintf(log, "state2_flags=0x%" PRIx64 "\n", (uint64_t)q.out.state.flags);
        if (q.out.state.flags) r = -EIO;
    }
    if (!rc) rc = r;
    struct drm_sgpu_query_gpu_page_faults faults = {0};
    r = query(log, fd, SGPU_INFO_GPU_PAGE_FAULTS, &faults, sizeof(faults));
    if (!r) {
        result->faults_valid = true; result->fault_count = faults.num_faults;
        for (unsigned i = 0; i < 4; i++) result->fault_addr[i] = faults.fault_addr[i];
        fprintf(log, "fault_count=%u\n", faults.num_faults);
        for (unsigned i = 0; i < SGPU_INFO_GPU_PAGE_FAULTS_MAX; ++i)
            fprintf(log, "fault[%u]=0x%" PRIx64 "\n", i, (uint64_t)faults.fault_addr[i]);
        if (faults.num_faults) r = -EIO;
    }
    return rc ? rc : r;
}

static int cache(FILE *log, int fd, const struct buffer *b, bool cpu, bool output)
{
    struct drm_sgpu_cache_sync sync = {.op_flags =
        (cpu ? SGPU_GEM_CACHESYNC_MODE_FOR_CPU : SGPU_GEM_CACHESYNC_MODE_FOR_GPU)
        | SGPU_GEM_CACHESYNC_TYPE_CPU_READ | SGPU_GEM_CACHESYNC_TYPE_CPU_WRITE
        | SGPU_GEM_CACHESYNC_TYPE_GPU_READ
        | (output ? SGPU_GEM_CACHESYNC_TYPE_GPU_WRITE : 0)};
    struct drm_amdgpu_gem_op op = {.handle = b->handle, .op = AMDGPU_GEM_OP_CACHESYNC,
                                   .value = (uintptr_t)&sync};
    return call(log, fd, cpu ? "CACHE_CPU" : "CACHE_GPU", DRM_IOCTL_AMDGPU_GEM_OP, &op);
}

static void preserve(int *rc, int next) { if (!*rc) *rc = next; }

/* Same construction as the proven shader_ib(), with COMPUTE_NUM_THREAD_* and
 * the DISPATCH_DIRECT dimensions parameterised. Everything else, including
 * RSRC1/RSRC2, the user-data convention and the ACQUIRE_MEM, is unchanged.
 * open() checks this reproduces shader_ib() exactly at 1x1x1. */
static int build_ib(volatile uint32_t *p, uint64_t descriptor_va, uint64_t program_va,
                    uint64_t metadata_va, const uint32_t local[3], const uint32_t grid[3],
                    bool skip_dispatch)
{
    unsigned n = 0;
    const uint32_t st[][2] = {
        {0x240, 0x10000}, {0x210, 0}, {0x211, 0}, {0x218, 0x180},
        {0x216, 0xffffffff}, {0x217, 0}, {0x219, 0}, {0x21a, 0},
        {0x20d, 0}, {0x27d, 0}, {0x224, 0}, {0x225, 0}, {0x226, 0}, {0x227, 0}, {0x20b, 0},
        {0x207, local[0]}, {0x208, local[1]}, {0x209, local[2]},
        {0x20c, (uint32_t)(program_va >> 8)},
        {0x212, 0x002c0000}, {0x228, 0x80000030}, {0x241, (uint32_t)metadata_va},
        {0x213, 6u}, {0x215, 0},
        {0x242u, (uint32_t)descriptor_va},
    };
    for (unsigned i = 0; i < sizeof(st) / sizeof(st[0]); i++) n = shreg(p, n, st[i][0], st[i][1]);
    if (!skip_dispatch) {
        p[n++] = PACKET3(PACKET3_DISPATCH_DIRECT, 3) | 2;
        p[n++] = grid[0]; p[n++] = grid[1]; p[n++] = grid[2]; p[n++] = 0xa045;
    } else {
        for (unsigned i = 0; i < 5; i++) p[n++] = PACKET3(PACKET3_NOP, 0x3fff);
    }
    p[n++] = PACKET3(PACKET3_ACQUIRE_MEM, 6);
    p[n++] = 0; p[n++] = 0xffffffff; p[n++] = 0xff; p[n++] = 0; p[n++] = 0;
    p[n++] = 10; p[n++] = 0xc3a0;
    return n <= IB_DWORDS ? 0 : -EOVERFLOW;
}

/* Refuse to diverge from the proven IB at the geometry everything else was
 * proven at. Runs once per session, before any submit. */
static int ib_equivalence(FILE *log, uint64_t descriptor_va, uint64_t program_va,
                          uint64_t metadata_va)
{
    static const uint32_t one[3] = {1, 1, 1};
    uint32_t a[IB_DWORDS], b[IB_DWORDS];
    for (unsigned i = 0; i < IB_DWORDS; i++) a[i] = b[i] = PACKET3(PACKET3_NOP, 0x3fff);
    for (unsigned control = 0; control < 2; control++) {
        int rc = shader_ib(a, 0, descriptor_va, program_va, metadata_va, control != 0, true);
        if (!rc) rc = build_ib(b, descriptor_va, program_va, metadata_va, one, one,
                               control != 0);
        if (rc) return rc;
        for (unsigned i = 0; i < IB_DWORDS; i++)
            if (a[i] != b[i]) {
                fprintf(log, "ib_equivalence=FAIL control=%u word=%u proven=0x%08x new=0x%08x\n",
                        control, i, a[i], b[i]);
                return -EIO;
            }
    }
    fprintf(log, "ib_equivalence=PASS geometry=1x1x1 words=%u\n", IB_DWORDS);
    return 0;
}

/* bo[0]=IB, bo[1..count]=data resources, bo[count+1]=program, [count+2]=table */
static unsigned program_bo(const struct sgpu_submit_multi *s) { return s->resource_count + 1; }
static unsigned table_bo(const struct sgpu_submit_multi *s) { return s->resource_count + 2; }

/* Publish one 16-byte buffer descriptor per slot, slot i at table byte i*16. */
static void publish_table(struct sgpu_submit_multi *s)
{
    volatile uint32_t *d = s->bo[table_bo(s)].cpu;
    for (unsigned i = 0; i < s->slot_count; i++) {
        const struct buffer *r = &s->bo[1 + s->slot_resource[i]];
        d[i * 4 + 0] = (uint32_t)r->va;
        d[i * 4 + 1] = (uint32_t)(r->va >> 32);
        d[i * 4 + 2] = r->bytes;
        d[i * 4 + 3] = 0x30014fac;
        fprintf(s->log, "descriptor slot=%u table_offset=0x%x resource=%u handle=%u"
                " va=0x%" PRIx64 " words=%08x,%08x,%08x,%08x\n",
                i, i * 16u, s->slot_resource[i], r->handle, r->va,
                d[i * 4], d[i * 4 + 1], d[i * 4 + 2], d[i * 4 + 3]);
    }
}

static int check_program(FILE *log, const uint32_t *p)
{
    if (p[0x140 / 4] != 0x40140 || p[0x144 / 4] != 0x00100001 ||
        p[0x148 / 4] || p[0x14c / 4] != 0x0003dfac) {
        fprintf(log, "program_metadata_rejected=%08x,%08x,%08x,%08x\n",
                p[0x140 / 4], p[0x144 / 4], p[0x148 / 4], p[0x14c / 4]);
        return -EINVAL;
    }
    return 0;
}

/* Copy the program in and apply the one proven metadata VA fixup. */
static int upload_program(struct sgpu_submit_multi *s, const uint32_t *program)
{
    struct buffer *b = &s->bo[program_bo(s)];
    uint32_t original[BO_BYTES / 4];
    unsigned changed = 0;
    int rc = check_program(s->log, program);
    if (rc) return rc;
    memcpy((void *)b->cpu, program, BO_BYTES);
    memcpy(original, program, BO_BYTES);
    b->cpu[0x140 / 4] = (uint32_t)(b->va + 0x140);
    for (unsigned i = 0; i < BO_BYTES / 4; i++)
        if (b->cpu[i] != original[i]) {
            ++changed;
            if (i != 0x140 / 4) return -EIO;
        }
    fprintf(s->log, "program_va=0x%" PRIx64 " metadata_va=0x%" PRIx64
            " program_patch_dwords=%u instructions_unchanged=1\n",
            b->va, b->va + 0x140, changed);
    return 0;
}

int sgpu_submit_multi_open(const struct sgpu_submit_multi_request *request,
                           struct sgpu_submit_multi **out_session,
                           struct sgpu_submit_multi_result *result)
{
    if (!out_session) return -EINVAL;
    *out_session = NULL;
    if (!result) return -EINVAL;
    *result = (struct sgpu_submit_multi_result){.status = -EINVAL};
    if (!request || !request->log || !request->program ||
        request->program_bytes != BO_BYTES ||
        !request->resource_count || request->resource_count > SGPU_SUBMIT_MULTI_MAX_RESOURCES ||
        !request->slot_count || request->slot_count > SGPU_SUBMIT_MULTI_MAX_SLOTS)
        return -EINVAL;
    for (unsigned i = 0; i < request->slot_count; i++)
        if (request->slot_resource[i] >= request->resource_count) return -EINVAL;
    for (unsigned i = 0; i < request->resource_count; i++) {
        if (request->resource[i].bytes != BO_BYTES || !request->resource[i].va) return -EINVAL;
        if (request->resource[i].va == request->program_va ||
            request->resource[i].va == request->descriptor_va) return -EINVAL;
        for (unsigned j = 0; j < i; j++)
            if (request->resource[i].va == request->resource[j].va) return -EINVAL;
    }
    /* The shader takes the high half of the descriptor-table address from
     * s_getpc_b64, so program and table must share it. See
     * isa/xclipse-940-decode.md. */
    if (!request->program_va || !request->descriptor_va ||
        request->program_va == request->descriptor_va ||
        (request->program_va >> 32) != (request->descriptor_va >> 32)) return -EINVAL;

    FILE *log = request->log;
    struct sgpu_submit_multi *s = calloc(1, sizeof(*s));
    if (!s) { result->status = -ENOMEM; return -ENOMEM; }
    s->log = log;
    s->resource_count = request->resource_count;
    s->slot_count = request->slot_count;
    s->bo_count = request->resource_count + 3;
    s->program_va = request->program_va;
    s->descriptor_va = request->descriptor_va;
    for (unsigned i = 0; i < s->slot_count; i++) s->slot_resource[i] = request->slot_resource[i];
    for (unsigned i = 0; i < 3; i++) { s->local[i] = 1; s->grid[i] = 1; }
    for (unsigned i = 0; i < MAX_BO; i++) s->bo[i].cpu = MAP_FAILED;

    int fd = open("/dev/dri/renderD128", O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        int error = errno;
        fprintf(log, "open_render_raw=%d errno=%d\n", fd, error);
        result->status = error ? -error : -EIO; free(s); return result->status;
    }
    s->fd = fd;
    int rc = 0;
    struct drm_amdgpu_info_device dev = {0};
    if ((rc = query(log, fd, AMDGPU_INFO_DEV_INFO, &dev, sizeof(dev)))) goto out;
    fprintf(log, "device=0x%x chip_rev=0x%x family=%u va_max=0x%" PRIx64 "\n",
            dev.device_id, dev.chip_rev, dev.family, (uint64_t)dev.virtual_address_max);
    if (dev.device_id != 0x73a0 || dev.chip_rev != 0x02600200 || dev.family != 147) {
        rc = -ENODEV; goto out;
    }
    struct drm_amdgpu_info_hw_ip ip = {0};
    struct drm_amdgpu_info iq = {.query = AMDGPU_INFO_HW_IP_INFO,
        .query_hw_ip = {.type = AMDGPU_HW_IP_COMPUTE},
        .return_pointer = (uintptr_t)&ip, .return_size = sizeof(ip)};
    if ((rc = call(log, fd, "HW_IP_INFO", DRM_IOCTL_AMDGPU_INFO, &iq))) goto out;
    if (!(ip.available_rings & 2) || !ip.ib_start_alignment || !ip.ib_size_alignment ||
        (IB_DWORDS * 4) % ip.ib_size_alignment) { rc = -EINVAL; goto out; }
    uint64_t alignment = dev.virtual_address_alignment;
    long page = sysconf(_SC_PAGESIZE);
    if (page <= 0 || !alignment || !dev.gart_page_size) { rc = -EINVAL; goto out; }
    if (alignment < dev.gart_page_size) alignment = dev.gart_page_size;
    if (alignment < (uint64_t)page) alignment = (uint64_t)page;
    if (alignment < ip.ib_start_alignment) alignment = ip.ib_start_alignment;
    union drm_amdgpu_ctx ctx = {.in = {.op = AMDGPU_CTX_OP_ALLOC_CTX,
                                       .priority = AMDGPU_CTX_PRIORITY_NORMAL}};
    if ((rc = call(log, fd, "CTX_ALLOC", DRM_IOCTL_AMDGPU_CTX, &ctx))) goto out;
    s->context = ctx.out.alloc.ctx_id; result->context = s->context;
    if ((rc = state(log, fd, s->context, "before", &result->before))) goto out;

    for (unsigned i = 0; i < s->bo_count; ++i) {
        uint64_t cursor;
        const char *role;
        if (i == 0) { cursor = 0x08000000ull; role = "ib"; }
        else if (i <= s->resource_count) { cursor = request->resource[i - 1].va; role = "resource"; }
        else if (i == program_bo(s)) { cursor = request->program_va; role = "program"; }
        else { cursor = request->descriptor_va; role = "table"; }
        s->bo[i].bytes = BO_BYTES;
        if ((rc = sgpu_memory_layout(cursor, dev.virtual_address_max, alignment,
                                     s->bo[i].bytes, &s->bo[i].va))) goto out;
        union drm_amdgpu_gem_create create = {.in = {.bo_size = s->bo[i].bytes,
            .alignment = alignment, .domains = AMDGPU_GEM_DOMAIN_GTT,
            .domain_flags = AMDGPU_GEM_CREATE_CPU_ACCESS_REQUIRED}};
        if ((rc = call(log, fd, "GEM_CREATE", DRM_IOCTL_AMDGPU_GEM_CREATE, &create))) goto out;
        s->bo[i].handle = create.out.handle;
        result->handles[i] = s->bo[i].handle;
        fprintf(log, "bo=%u role=%s index=%u handle=%u va=0x%" PRIx64 " bytes=%u\n",
                i, role, i == 0 ? 0u : i <= s->resource_count ? i - 1 : 0u,
                s->bo[i].handle, s->bo[i].va, s->bo[i].bytes);
        union drm_amdgpu_gem_mmap mm = {.in = {.handle = s->bo[i].handle}};
        if ((rc = call(log, fd, "GEM_MMAP", DRM_IOCTL_AMDGPU_GEM_MMAP, &mm))) goto out;
        errno = 0;
        s->bo[i].cpu = mmap(NULL, s->bo[i].bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd,
                            (off_t)mm.out.addr_ptr);
        if (s->bo[i].cpu == MAP_FAILED) { rc = -errno; goto out; }
        for (unsigned j = 0; j < s->bo[i].bytes / 4; ++j) s->bo[i].cpu[j] = sentinel;
        struct drm_amdgpu_gem_va va = {.handle = s->bo[i].handle,
            .operation = AMDGPU_VA_OP_MAP,
            .flags = AMDGPU_VM_PAGE_READABLE | AMDGPU_VM_PAGE_WRITEABLE |
                     (i == 0 || i == program_bo(s) ? AMDGPU_VM_PAGE_EXECUTABLE : 0),
            .va_address = s->bo[i].va, .map_size = s->bo[i].bytes};
        if ((rc = call(log, fd, "VA_MAP", DRM_IOCTL_AMDGPU_GEM_VA, &va))) goto out;
        s->bo[i].mapped = true;
    }
    result->handle_count = s->bo_count;
    for (unsigned i = 0; i < IB_DWORDS; ++i) s->bo[0].cpu[i] = PACKET3(PACKET3_NOP, 0x3fff);
    if ((rc = upload_program(s, request->program))) goto out;
    /* The table BO starts fully zeroed, not sentinel-filled: only the
     * published slots may be non-zero. */
    for (unsigned j = 0; j < BO_BYTES / 4; ++j) s->bo[table_bo(s)].cpu[j] = 0;
    publish_table(s);
    if ((rc = ib_equivalence(log, s->bo[table_bo(s)].va, s->bo[program_bo(s)].va,
                             s->bo[program_bo(s)].va + 0x140))) goto out;

    struct drm_amdgpu_bo_list_entry entries[MAX_BO];
    memset(entries, 0, sizeof(entries));
    for (unsigned i = 0; i < s->bo_count; i++) entries[i].bo_handle = s->bo[i].handle;
    union drm_amdgpu_bo_list bl = {.in = {.operation = AMDGPU_BO_LIST_OP_CREATE,
        .bo_number = s->bo_count, .bo_info_size = sizeof(entries[0]),
        .bo_info_ptr = (uintptr_t)entries}};
    if ((rc = call(log, fd, "BO_LIST_CREATE", DRM_IOCTL_AMDGPU_BO_LIST, &bl))) goto out;
    s->list = bl.out.list_handle; result->bo_list = s->list;
    fprintf(log, "bo_list=%u count=%u resources=%u slots=%u\n",
            s->list, s->bo_count, s->resource_count, s->slot_count);
    result->prepared = true; result->status = 0;
    *out_session = s;
    fprintf(log, "multi_open=PASS context=%u bo_list=%u\n", s->context, s->list);
    return 0;
out:
    result->status = rc;
    return sgpu_submit_multi_close(s, result);
}

int sgpu_submit_multi_set_program(struct sgpu_submit_multi *s, const uint32_t *program,
                                  size_t bytes)
{
    if (!s || !program || bytes != BO_BYTES) return -EINVAL;
    if (s->failed || s->pending) return -EIO;
    fprintf(s->log, "rebind=program steps_so_far=%u\n", s->steps);
    int rc = upload_program(s, program);
    if (rc) s->failed = true;
    return rc;
}

int sgpu_submit_multi_bind(struct sgpu_submit_multi *s, unsigned slot, unsigned resource)
{
    if (!s || slot >= s->slot_count || resource >= s->resource_count) return -EINVAL;
    if (s->failed || s->pending) return -EIO;
    fprintf(s->log, "rebind=resource slot=%u from=%u to=%u\n", slot,
            s->slot_resource[slot], resource);
    s->slot_resource[slot] = resource;
    publish_table(s);
    return 0;
}

int sgpu_submit_multi_set_geometry(struct sgpu_submit_multi *s,
                                   const uint32_t local_size[3], const uint32_t grid[3])
{
    if (!s || !local_size || !grid) return -EINVAL;
    if (s->failed || s->pending) return -EIO;
    for (unsigned i = 0; i < 3; i++)
        if (!local_size[i] || !grid[i] || local_size[i] > 1024 || grid[i] > 65535)
            return -EINVAL;
    for (unsigned i = 0; i < 3; i++) { s->local[i] = local_size[i]; s->grid[i] = grid[i]; }
    fprintf(s->log, "geometry local=%ux%ux%u grid=%ux%ux%u invocations=%llu\n",
            s->local[0], s->local[1], s->local[2], s->grid[0], s->grid[1], s->grid[2],
            (unsigned long long)s->local[0] * s->local[1] * s->local[2] *
            s->grid[0] * s->grid[1] * s->grid[2]);
    return 0;
}

int sgpu_submit_multi_seed(struct sgpu_submit_multi *s, unsigned resource,
                           uint32_t dword_index, uint32_t value)
{
    if (!s || resource >= s->resource_count || dword_index >= BO_BYTES / 4) return -EINVAL;
    if (s->failed || s->pending) return -EIO;
    if (value == sentinel) return -EINVAL;
    s->bo[1 + resource].cpu[dword_index] = value;
    fprintf(s->log, "seed resource=%u index=%u value=%08x\n", resource, dword_index, value);
    return 0;
}

int sgpu_submit_multi_peek(const struct sgpu_submit_multi *s, unsigned resource,
                           uint32_t dword_index, uint32_t *out)
{
    if (!s || !out || resource >= s->resource_count || dword_index >= BO_BYTES / 4)
        return -EINVAL;
    *out = s->bo[1 + resource].cpu[dword_index];
    return 0;
}

int sgpu_submit_multi_step(struct sgpu_submit_multi *s,
                           const struct sgpu_submit_multi_check *check,
                           struct sgpu_submit_multi_result *result)
{
    if (!result) return -EINVAL;
    *result = (struct sgpu_submit_multi_result){.status = -EINVAL};
    if (!s || !check) return -EINVAL;
    if (s->failed || s->pending) { result->status = -EIO; return -EIO; }
    if (check->resource >= s->resource_count || check->dword_index >= BO_BYTES / 4 ||
        check->expected == sentinel) return -EINVAL;
    {
        const uint32_t w = check->allowed_words ? check->allowed_words : 1u;
        const uint32_t c = check->expect_changed ? check->expect_changed : 1u;
        if (w > BO_BYTES / 4 - check->dword_index || c > w) return -EINVAL;
    }
    FILE *log = s->log;
    int fd = s->fd, rc = 0;
    bool completed = false;
    result->context = s->context; result->bo_list = s->list;
    result->handle_count = s->bo_count;
    for (unsigned i = 0; i < s->bo_count; i++) result->handles[i] = s->bo[i].handle;
    fprintf(log, "multi_step=%u context=%u bo_list=%u check_resource=%u index=%u"
            " expected=%08x control=%u\n", ++s->steps, s->context, s->list,
            check->resource, check->dword_index, check->expected, check->skip_dispatch);
    for (unsigned i = 0; i < s->slot_count; i++)
        fprintf(log, "step_binding slot=%u resource=%u handle=%u va=0x%" PRIx64 "\n",
                i, s->slot_resource[i], s->bo[1 + s->slot_resource[i]].handle,
                s->bo[1 + s->slot_resource[i]].va);
    if ((rc = state(log, fd, s->context, "before", &result->before))) goto after;
    if (s->steps > 1 && (rc = cache(log, fd, &s->bo[0], true, false))) goto after;
    for (unsigned i = 0; i < IB_DWORDS; i++) s->bo[0].cpu[i] = PACKET3(PACKET3_NOP, 0x3fff);
    if ((rc = build_ib(s->bo[0].cpu, s->bo[table_bo(s)].va, s->bo[program_bo(s)].va,
                       s->bo[program_bo(s)].va + 0x140, s->local, s->grid,
                       check->skip_dispatch))) goto after;
    /* Everything the CPU wrote is folded into the baseline, so only GPU
     * writes can show up as changed words. */
    for (unsigned i = 0; i < s->resource_count; i++)
        memcpy(s->baseline[i], (const void *)s->bo[1 + i].cpu, BO_BYTES);
    for (unsigned i = 0; i < s->bo_count; i++)
        if ((rc = cache(log, fd, &s->bo[i], false, i >= 1 && i <= s->resource_count))) goto after;
    struct drm_amdgpu_cs_chunk_ib ib = {.va_start = s->bo[0].va, .ib_bytes = IB_DWORDS * 4,
                                        .ip_type = AMDGPU_HW_IP_COMPUTE, .ring = 1};
    struct drm_amdgpu_cs_chunk chunk = {.chunk_id = AMDGPU_CHUNK_ID_IB,
        .length_dw = sizeof(ib) / 4, .chunk_data = (uintptr_t)&ib};
    uint64_t pointers[] = {(uintptr_t)&chunk};
    union drm_amdgpu_cs cs = {.in = {.ctx_id = s->context, .bo_list_handle = s->list,
        .num_chunks = 1, .chunks = (uintptr_t)pointers}};
    result->prepared = true;
    rc = call_recorded(log, fd, "CS_SUBMIT", DRM_IOCTL_AMDGPU_CS, &cs, &result->cs);
    if (rc) goto after;
    s->pending = true; result->seqno = cs.out.handle;
    fprintf(log, "cs_seqno=%" PRIu64 "\n", (uint64_t)cs.out.handle);
    if (!cs.out.handle || cs.out.handle <= s->seqno) { rc = -EIO; goto after; }
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now)) { rc = -errno; goto after; }
    union drm_amdgpu_wait_cs wait = {.in = {.handle = cs.out.handle,
        .timeout = (uint64_t)now.tv_sec * 1000000000 + now.tv_nsec + 2000000000,
        .ip_type = AMDGPU_HW_IP_COMPUTE, .ring = 1, .ctx_id = s->context}};
    rc = call_recorded(log, fd, "WAIT_CS", DRM_IOCTL_AMDGPU_WAIT_CS, &wait, &result->wait);
    result->wait_status = wait.out.status;
    if (rc) goto after;
    if (wait.out.status) { rc = -ETIMEDOUT; goto after; }
    s->pending = false; completed = true; s->seqno = cs.out.handle;
    for (unsigned i = 0; i < s->resource_count; i++)
        if ((rc = cache(log, fd, &s->bo[1 + i], true, true))) goto after;

    const uint32_t window = check->allowed_words ? check->allowed_words : 1u;
    const uint32_t want_changed = check->expect_changed ? check->expect_changed : 1u;
    uint32_t total = 0, bad = 0;
    for (unsigned r = 0; r < s->resource_count; r++) {
        uint32_t changed = 0;
        for (unsigned i = 0; i < BO_BYTES / 4; ++i) {
            if (s->bo[1 + r].cpu[i] == s->baseline[r][i]) continue;
            ++changed;
            if (r != check->resource || i < check->dword_index ||
                i >= check->dword_index + window) {
                if (bad < 8)
                    fprintf(log, "guard_violation resource=%u index=%u before=%08x after=%08x\n",
                            r, i, s->baseline[r][i], s->bo[1 + r].cpu[i]);
                ++bad;
            }
        }
        result->changed_words[r] = changed;
        total += changed;
        fprintf(log, "resource=%u handle=%u changed_words=%u scanned_words=%u\n",
                r, s->bo[1 + r].handle, changed, BO_BYTES / 4);
    }
    result->total_changed = total; result->bad_guards = bad;
    result->readback = s->bo[1 + check->resource].cpu[check->dword_index];
    result->readback_valid = true;
    fprintf(log, "readback resource=%u index=%u value=%08x expected=%08x"
            " total_changed=%u want_changed=%u window=%u bad_guards=%u\n",
            check->resource, check->dword_index, result->readback, check->expected,
            total, want_changed, window, bad);
    if (check->skip_dispatch) {
        bool control = total == 0 && bad == 0;
        fprintf(log, "no_dispatch_control=%s\n", control ? "PASS" : "FAIL");
        if (!control) rc = -EIO;
    } else {
        const bool value_ok = check->range ?
            (result->readback >= check->expected && result->readback <= check->expected_max) :
            result->readback == check->expected;
        if (check->range)
            fprintf(log, "readback_range low=%08x high=%08x accepted=%u\n",
                    check->expected, check->expected_max, value_ok);
        if (!value_ok || total != want_changed || bad) rc = -EIO;
    }
after:
    preserve(&rc, state(log, fd, s->context, "after", &result->after));
    if (rc) s->failed = true;
    result->status = rc; result->fence_completed = completed;
    fprintf(log, "multi_result=%s status=%d fence_completed=%u\n", rc ? "FAIL" : "PASS",
            rc, completed);
    return rc;
}

int sgpu_submit_multi_close(struct sgpu_submit_multi *s,
                            struct sgpu_submit_multi_result *result)
{
    if (!s || !result) return -EINVAL;
    int rc = result->status, fd = s->fd;
    FILE *log = s->log;
    if (s->pending) {
        fprintf(log, "%s\n", "completion_unproven=1 kernel_fd_release_owns_retirement");
        result->retirement_deferred = true;
        for (unsigned i = 0; i < MAX_BO; i++) if (s->bo[i].cpu != MAP_FAILED) {
            errno = 0; int r = munmap((void *)s->bo[i].cpu, s->bo[i].bytes);
            preserve(&rc, r ? -errno : 0);
        }
    } else {
        if (s->list) {
            union drm_amdgpu_bo_list b = {.in = {.operation = AMDGPU_BO_LIST_OP_DESTROY,
                                                 .list_handle = s->list}};
            preserve(&rc, call(log, fd, "BO_LIST_DESTROY", DRM_IOCTL_AMDGPU_BO_LIST, &b));
        }
        for (unsigned i = 0; i < MAX_BO; ++i) {
            if (s->bo[i].mapped) {
                struct drm_amdgpu_gem_va v = {.handle = s->bo[i].handle,
                    .operation = AMDGPU_VA_OP_UNMAP, .va_address = s->bo[i].va,
                    .map_size = s->bo[i].bytes};
                preserve(&rc, call(log, fd, "VA_UNMAP", DRM_IOCTL_AMDGPU_GEM_VA, &v));
            }
            if (s->bo[i].cpu != MAP_FAILED) {
                errno = 0; int r = munmap((void *)s->bo[i].cpu, s->bo[i].bytes);
                preserve(&rc, r ? -errno : 0);
            }
            if (s->bo[i].handle) {
                struct drm_gem_close c = {.handle = s->bo[i].handle};
                preserve(&rc, call(log, fd, "GEM_CLOSE", DRM_IOCTL_GEM_CLOSE, &c));
            }
        }
        if (s->context) {
            union drm_amdgpu_ctx c = {.in = {.op = AMDGPU_CTX_OP_FREE_CTX,
                                             .ctx_id = s->context}};
            preserve(&rc, call(log, fd, "CTX_FREE", DRM_IOCTL_AMDGPU_CTX, &c));
        }
    }
    errno = 0; int closed = close(fd); int close_error = errno;
    preserve(&rc, closed ? -close_error : 0);
    result->fd_closed = closed == 0;
    result->status = rc;
    fprintf(log, "multi_close status=%d steps=%u\n", rc, s->steps);
    free(s);
    return rc;
}
