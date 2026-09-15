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

/* Samsung source gfx_v10_0_ring_test_ib: WRITE_DATA + WR_CONFIRM.
 * Its adaptation from kernel WB/GART to two userspace BOs is experimental.
 * Padding matches compute ring align_mask=0xff and generic_pad_ib.
 * This tests CP memory writes, NOT shader ISA or Vulkan functionality. */
enum { BO_BYTES = 65536, IB_DWORDS = 256, TARGET = 16 };
static const uint32_t sentinel = 0xcafedead;
_Static_assert(sizeof(struct drm_amdgpu_cs_chunk_ib) == 32, "IB ABI");
_Static_assert(sizeof(struct drm_amdgpu_cs_chunk) == 16, "chunk ABI");
_Static_assert(sizeof(union drm_amdgpu_cs) == 24, "CS ABI");
struct buffer { uint32_t handle; uint64_t va; volatile uint32_t *cpu; bool mapped; };
static int call(int fd, const char *name, unsigned long request, void *arg)
{
    errno = 0;
    int raw = ioctl(fd, request, arg), error = errno;
    printf("op=%s request=0x%lx raw=%d errno=%d\n", name, request, raw, error);
    return raw < 0 ? -error : 0;
}
static int query(int fd, uint32_t type, void *out, uint32_t size)
{
    struct drm_amdgpu_info q = {.query=type, .return_size=size,
        .return_pointer=(uintptr_t)out};
    return call(fd, "INFO", DRM_IOCTL_AMDGPU_INFO, &q);
}
static int state(int fd, uint32_t context, const char *phase)
{
    printf("state_phase=%s context=%u\n", phase, context);
    union drm_amdgpu_ctx q = {.in={.op=AMDGPU_CTX_OP_QUERY_STATE, .ctx_id=context}};
    int rc = call(fd, "CTX_STATE", DRM_IOCTL_AMDGPU_CTX, &q);
    if (!rc) {
        printf("hangs=%u reset=%u flags=0x%" PRIx64 "\n", q.out.state.hangs,
            q.out.state.reset_status, (uint64_t)q.out.state.flags);
        if (q.out.state.hangs || q.out.state.reset_status) rc = -EIO;
    }
    q = (union drm_amdgpu_ctx){.in={.op=AMDGPU_CTX_OP_QUERY_STATE2, .ctx_id=context}};
    int r = call(fd, "CTX_STATE2", DRM_IOCTL_AMDGPU_CTX, &q);
    if (!r) {
        printf("state2_flags=0x%" PRIx64 "\n", (uint64_t)q.out.state.flags);
        if (q.out.state.flags) r = -EIO;
    }
    if (!rc) rc = r;
    struct drm_sgpu_query_gpu_page_faults faults = {0};
    r = query(fd, SGPU_INFO_GPU_PAGE_FAULTS, &faults, sizeof(faults));
    if (!r) {
        printf("fault_count=%u\n", faults.num_faults);
        for (unsigned i=0; i<SGPU_INFO_GPU_PAGE_FAULTS_MAX; ++i)
            printf("fault[%u]=0x%" PRIx64 "\n", i, (uint64_t)faults.fault_addr[i]);
        if (faults.num_faults) r = -EIO;
    }
    return rc ? rc : r;
}
static int cache(int fd, const struct buffer *b, bool cpu, bool output)
{
    struct drm_sgpu_cache_sync sync = {.op_flags=
        (cpu ? SGPU_GEM_CACHESYNC_MODE_FOR_CPU : SGPU_GEM_CACHESYNC_MODE_FOR_GPU)
        | SGPU_GEM_CACHESYNC_TYPE_CPU_READ | SGPU_GEM_CACHESYNC_TYPE_CPU_WRITE
        | SGPU_GEM_CACHESYNC_TYPE_GPU_READ
        | (output ? SGPU_GEM_CACHESYNC_TYPE_GPU_WRITE : 0)};
    struct drm_amdgpu_gem_op op = {.handle=b->handle,
        .op=AMDGPU_GEM_OP_CACHESYNC, .value=(uintptr_t)&sync};
    printf("cache_handle=%u flags=0x%x whole_bo=1\n", b->handle, sync.op_flags);
    return call(fd, cpu ? "CACHE_CPU" : "CACHE_GPU", DRM_IOCTL_AMDGPU_GEM_OP, &op);
}
static void preserve(int *rc, int next) { if (!*rc) *rc=next; }
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    bool submit = argc >= 2 && !strcmp(argv[1], "--submit");
    if (argc < 2 || argc > 3 || (!submit && strcmp(argv[1], "--prepare"))) {
        fprintf(stderr, "usage: %s --prepare|--submit [expected-u32]\n", argv[0]); return 2;
    }
    uint32_t value=0xdeadbeef;
    if (argc == 3) {
        char *end; errno=0; unsigned long long n=strtoull(argv[2], &end, 0);
        if (errno || !*argv[2] || *end || n>UINT32_MAX || n==sentinel) return 2;
        value=(uint32_t)n;
    }
    printf("mode=%s expected=0x%08x sentinel=0x%08x timeout_ns=2000000000\n",
        submit ? "submit" : "prepare", value, sentinel);
    int fd=open("/dev/dri/renderD128", O_RDWR|O_CLOEXEC);
    if (fd<0) { perror("open-render"); return 1; }
    int rc=0; uint32_t context=0, list=0;
    bool pending=false, completed=false, verified=false;
    struct buffer bo[2]={{.cpu=MAP_FAILED},{.cpu=MAP_FAILED}};
    struct drm_amdgpu_info_device dev={0};
    if ((rc=query(fd, AMDGPU_INFO_DEV_INFO, &dev, sizeof(dev)))) goto out;
    printf("device=0x%x chip_rev=0x%x family=%u va_min=0x%" PRIx64 " va_max=0x%" PRIx64 "\n",
        dev.device_id, dev.chip_rev, dev.family, (uint64_t)dev.virtual_address_offset,
        (uint64_t)dev.virtual_address_max);
    if (dev.device_id!=0x73a0 || dev.chip_rev!=0x02600200 || dev.family!=147) { rc=-ENODEV; goto out; }
    struct drm_amdgpu_info_hw_ip ip={0};
    struct drm_amdgpu_info iq={.query=AMDGPU_INFO_HW_IP_INFO,
        .query_hw_ip={.type=AMDGPU_HW_IP_COMPUTE}, .return_pointer=(uintptr_t)&ip,
        .return_size=sizeof(ip)};
    if ((rc=call(fd,"HW_IP_INFO",DRM_IOCTL_AMDGPU_INFO,&iq))) goto out;
    printf("ip=%u instance=0 ring=0 available=0x%x ib_start_alignment=%u ib_size_alignment=%u\n",
        AMDGPU_HW_IP_COMPUTE,ip.available_rings,ip.ib_start_alignment,ip.ib_size_alignment);
    if (!(ip.available_rings&1) || !ip.ib_start_alignment || !ip.ib_size_alignment ||
        (IB_DWORDS*4)%ip.ib_size_alignment) { rc=-EINVAL; goto out; }
    uint64_t alignment=dev.virtual_address_alignment, cursor=dev.virtual_address_offset;
    long page=sysconf(_SC_PAGESIZE);
    if (page<=0 || !alignment || !dev.gart_page_size) {rc=-EINVAL; goto out;}
    if (alignment<dev.gart_page_size) alignment=dev.gart_page_size;
    if (alignment<(uint64_t)page) alignment=(uint64_t)page;
    if (alignment<ip.ib_start_alignment) alignment=ip.ib_start_alignment;
    union drm_amdgpu_ctx ctx={.in={.op=AMDGPU_CTX_OP_ALLOC_CTX,.priority=AMDGPU_CTX_PRIORITY_NORMAL}};
    if ((rc=call(fd,"CTX_ALLOC",DRM_IOCTL_AMDGPU_CTX,&ctx))) goto out;
    context=ctx.out.alloc.ctx_id;
    if ((rc=state(fd,context,"before"))) goto out;
    for (unsigned i=0;i<2;++i) {
        if ((rc=sgpu_memory_layout(cursor,dev.virtual_address_max,alignment,BO_BYTES,&bo[i].va))) goto out;
        cursor=bo[i].va+BO_BYTES;
        union drm_amdgpu_gem_create create={.in={.bo_size=BO_BYTES,.alignment=alignment,
            .domains=AMDGPU_GEM_DOMAIN_GTT,.domain_flags=AMDGPU_GEM_CREATE_CPU_ACCESS_REQUIRED}};
        if ((rc=call(fd,"GEM_CREATE",DRM_IOCTL_AMDGPU_GEM_CREATE,&create))) goto out;
        bo[i].handle=create.out.handle;
        printf("bo=%u role=%s handle=%u va=0x%" PRIx64 " bytes=%u alignment=%" PRIu64 "\n",
            i,i ? "output":"ib",bo[i].handle,bo[i].va,BO_BYTES,alignment);
        union drm_amdgpu_gem_mmap mm={.in={.handle=bo[i].handle}};
        if ((rc=call(fd,"GEM_MMAP",DRM_IOCTL_AMDGPU_GEM_MMAP,&mm))) goto out;
        errno=0;
        bo[i].cpu=mmap(NULL,BO_BYTES,PROT_READ|PROT_WRITE,MAP_SHARED,fd,(off_t)mm.out.addr_ptr);
        printf("mmap_offset=0x%" PRIx64 " cpu=%p errno=%d\n",(uint64_t)mm.out.addr_ptr,(void*)bo[i].cpu,errno);
        if (bo[i].cpu==MAP_FAILED) {rc=-errno;goto out;}
        for (unsigned j=0;j<BO_BYTES/4;++j) bo[i].cpu[j]=sentinel;
        struct drm_amdgpu_gem_va va={.handle=bo[i].handle,.operation=AMDGPU_VA_OP_MAP,
            .flags=AMDGPU_VM_PAGE_READABLE|AMDGPU_VM_PAGE_WRITEABLE|
                (i==0 ? AMDGPU_VM_PAGE_EXECUTABLE : 0),.va_address=bo[i].va,.map_size=BO_BYTES};
        printf("va_flags=0x%x\n",va.flags);
        if ((rc=call(fd,"VA_MAP",DRM_IOCTL_AMDGPU_GEM_VA,&va))) goto out;
        bo[i].mapped=true;
    }
    uint64_t target=bo[1].va+TARGET*4;
    for (unsigned i=0;i<IB_DWORDS;++i) bo[0].cpu[i]=PACKET3(PACKET3_NOP,0x3fff);
    bo[0].cpu[0]=PACKET3(PACKET3_WRITE_DATA,3);
    bo[0].cpu[1]=WRITE_DATA_DST_SEL(5)|WR_CONFIRM;
    bo[0].cpu[2]=(uint32_t)target; bo[0].cpu[3]=(uint32_t)(target>>32); bo[0].cpu[4]=value;
    printf("target_va=0x%" PRIx64 " ib_bytes=%u ib_flags=0 syncobj=none fence=CS-seqno/WAIT_CS\n",target,IB_DWORDS*4);
    for (unsigned i=0;i<IB_DWORDS;++i) printf("ib[%u]=0x%08x\n",i,bo[0].cpu[i]);
    for (unsigned i=0;i<BO_BYTES/4;++i) if (bo[1].cpu[i]!=sentinel) {rc=-EIO;goto out;}
    puts("negative_control=PASS output_all_sentinel_before_submit");
    struct drm_amdgpu_bo_list_entry entries[2]={{.bo_handle=bo[0].handle},{.bo_handle=bo[1].handle}};
    union drm_amdgpu_bo_list bl={.in={.operation=AMDGPU_BO_LIST_OP_CREATE,.bo_number=2,
        .bo_info_size=sizeof(entries[0]),.bo_info_ptr=(uintptr_t)entries}};
    if ((rc=call(fd,"BO_LIST_CREATE",DRM_IOCTL_AMDGPU_BO_LIST,&bl))) goto out;
    list=bl.out.list_handle;
    printf("bo_list=%u count=2 entries=%u:0,%u:0 entry_size=%zu\n",list,bo[0].handle,bo[1].handle,sizeof(entries[0]));
    if ((rc=cache(fd,&bo[0],false,false)) || (rc=cache(fd,&bo[1],false,true))) goto out;
    struct drm_amdgpu_cs_chunk_ib ib={.va_start=bo[0].va,.ib_bytes=IB_DWORDS*4,.ip_type=AMDGPU_HW_IP_COMPUTE};
    struct drm_amdgpu_cs_chunk chunk={.chunk_id=AMDGPU_CHUNK_ID_IB,.length_dw=sizeof(ib)/4,.chunk_data=(uintptr_t)&ib};
    uint64_t pointers[]={(uintptr_t)&chunk};
    union drm_amdgpu_cs cs={.in={.ctx_id=context,.bo_list_handle=list,.num_chunks=1,.chunks=(uintptr_t)pointers}};
    printf("context=%u cs_flags=0 num_chunks=1 chunk_id=%u length_dw=%u chunks_ptr=0x%" PRIx64
        " chunk_ptr=0x%" PRIx64 " data_ptr=0x%" PRIx64 "\n",context,chunk.chunk_id,chunk.length_dw,
        (uint64_t)cs.in.chunks,pointers[0],(uint64_t)chunk.chunk_data);
    if (!submit) {puts("prepared=PASS CS_not_called");goto out;}
    rc=call(fd,"CS_SUBMIT",DRM_IOCTL_AMDGPU_CS,&cs);
    if (rc) goto after;
    pending=true;
    printf("cs_seqno=%" PRIu64 "\n",(uint64_t)cs.out.handle);
    if (!cs.out.handle) {rc=-EIO;goto after;}
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC,&now)) {rc=-errno;goto after;}
    union drm_amdgpu_wait_cs wait={.in={.handle=cs.out.handle,
        .timeout=(uint64_t)now.tv_sec*1000000000+now.tv_nsec+2000000000,
        .ip_type=AMDGPU_HW_IP_COMPUTE,.ctx_id=context}};
    printf("wait_absolute_ns=%" PRIu64 "\n",(uint64_t)wait.in.timeout);
    rc=call(fd,"WAIT_CS",DRM_IOCTL_AMDGPU_WAIT_CS,&wait);
    printf("wait_union_raw=0x%" PRIx64 " status_valid=%u\n",(uint64_t)wait.out.status,rc==0);
    if (rc) goto after;
    if (wait.out.status) {rc=-ETIMEDOUT;goto after;}
    pending=false;completed=true;
    if ((rc=cache(fd,&bo[1],true,true))) goto after;
    unsigned changed=0, bad_guards=0;
    for (unsigned i=0;i<BO_BYTES/4;++i) {
        uint32_t actual=bo[1].cpu[i];
        if (actual!=sentinel) ++changed;
        if (i!=TARGET && actual!=sentinel) ++bad_guards;
    }
    printf("readback=0x%08x expected=0x%08x changed_words=%u bad_guards=%u\n",
        bo[1].cpu[TARGET],value,changed,bad_guards);
    verified=bo[1].cpu[TARGET]==value && changed==1 && !bad_guards;
    if (!verified) rc=-EIO;
after:
    preserve(&rc,state(fd,context,"after"));
out:
    if (pending) {
        puts("completion_unproven=1 skipping_explicit_resource_teardown kernel_fd_release_owns_retirement");
    } else {
        if (list) {union drm_amdgpu_bo_list b={.in={.operation=AMDGPU_BO_LIST_OP_DESTROY,.list_handle=list}};
            preserve(&rc,call(fd,"BO_LIST_DESTROY",DRM_IOCTL_AMDGPU_BO_LIST,&b));}
        for (unsigned i=0;i<2;++i) {
            if (bo[i].mapped) {struct drm_amdgpu_gem_va v={.handle=bo[i].handle,.operation=AMDGPU_VA_OP_UNMAP,
                .va_address=bo[i].va,.map_size=BO_BYTES};preserve(&rc,call(fd,"VA_UNMAP",DRM_IOCTL_AMDGPU_GEM_VA,&v));}
            if (bo[i].cpu!=MAP_FAILED) {errno=0;int r=munmap((void*)bo[i].cpu,BO_BYTES);printf("munmap=%d errno=%d\n",r,errno);preserve(&rc,r ? -errno:0);}
            if (bo[i].handle) {struct drm_gem_close c={.handle=bo[i].handle};preserve(&rc,call(fd,"GEM_CLOSE",DRM_IOCTL_GEM_CLOSE,&c));}
        }
        if (context) {union drm_amdgpu_ctx c={.in={.op=AMDGPU_CTX_OP_FREE_CTX,.ctx_id=context}};preserve(&rc,call(fd,"CTX_FREE",DRM_IOCTL_AMDGPU_CTX,&c));}
        errno=0;int r=close(fd);printf("close=%d errno=%d\n",r,errno);preserve(&rc,r ? -errno:0);
    }
    printf("result=%s status=%d fence_completed=%u memory_effect_verified=%u shader_tested=0\n",rc ? "FAIL":"PASS",rc,completed,verified);
    return rc ? 1:0;
}
