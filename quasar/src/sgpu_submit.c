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
#include "sgpu_program.h"
#include "sgpu_shader.h"
#include "sgpu_submit.h"
#include "sgpu_submit_validate.h"

/* Direct DRM submission backend, extracted from the verified shader probe. */
enum { BO_BYTES = 65536, IB_DWORDS = 256, TARGET = 16 };
#include "sgpu_submit_ib.h"
static const uint32_t sentinel = 0xcafedead;
_Static_assert(sizeof(struct drm_amdgpu_cs_chunk_ib) == 32, "IB ABI");
_Static_assert(sizeof(struct drm_amdgpu_cs_chunk) == 16, "chunk ABI");
_Static_assert(sizeof(union drm_amdgpu_cs) == 24, "CS ABI");
struct buffer { uint32_t handle, bytes; uint64_t va; volatile uint32_t *cpu; bool mapped; };
static int call_recorded(FILE *log, int fd, const char *name, unsigned long request, void *arg, struct sgpu_ioctl_result *record)
{
    errno = 0;
    int raw = ioctl(fd, request, arg), error = errno;
    fprintf(log,"op=%s request=0x%lx raw=%d errno=%d\n", name, request, raw, error);
    if (record) *record=(struct sgpu_ioctl_result){.called=true,.raw=raw,.error=error};
    return raw < 0 ? (error ? -error:-EIO) : 0;
}
static int call(FILE *log, int fd, const char *name, unsigned long request, void *arg)
{
    return call_recorded(log,fd,name,request,arg,NULL);
}
static int query(FILE *log, int fd, uint32_t type, void *out, uint32_t size)
{
    struct drm_amdgpu_info q = {.query=type, .return_size=size,
        .return_pointer=(uintptr_t)out};
    return call(log,fd, "INFO", DRM_IOCTL_AMDGPU_INFO, &q);
}
static int state(FILE *log, int fd, uint32_t context, const char *phase, struct sgpu_context_result *result)
{
    fprintf(log,"state_phase=%s context=%u\n", phase, context);
    union drm_amdgpu_ctx q = {.in={.op=AMDGPU_CTX_OP_QUERY_STATE, .ctx_id=context}};
    int rc = call(log,fd, "CTX_STATE", DRM_IOCTL_AMDGPU_CTX, &q);
    if (!rc) {
        result->state_valid=true;result->hangs=q.out.state.hangs;result->reset=q.out.state.reset_status;result->flags=q.out.state.flags;
        fprintf(log,"hangs=%u reset=%u flags=0x%" PRIx64 "\n", q.out.state.hangs,
            q.out.state.reset_status, (uint64_t)q.out.state.flags);
        if (q.out.state.hangs || q.out.state.reset_status) rc = -EIO;
    }
    q = (union drm_amdgpu_ctx){.in={.op=AMDGPU_CTX_OP_QUERY_STATE2, .ctx_id=context}};
    int r = call(log,fd, "CTX_STATE2", DRM_IOCTL_AMDGPU_CTX, &q);
    if (!r) {
        result->state2_valid=true;result->state2_flags=q.out.state.flags;
        fprintf(log,"state2_flags=0x%" PRIx64 "\n", (uint64_t)q.out.state.flags);
        if (q.out.state.flags) r = -EIO;
    }
    if (!rc) rc = r;
    struct drm_sgpu_query_gpu_page_faults faults = {0};
    r = query(log,fd, SGPU_INFO_GPU_PAGE_FAULTS, &faults, sizeof(faults));
    if (!r) {
        result->faults_valid=true;result->fault_count=faults.num_faults;
        for(unsigned i=0;i<4;i++) result->fault_addr[i]=faults.fault_addr[i];
        fprintf(log,"fault_count=%u\n", faults.num_faults);
        for (unsigned i=0; i<SGPU_INFO_GPU_PAGE_FAULTS_MAX; ++i)
            fprintf(log,"fault[%u]=0x%" PRIx64 "\n", i, (uint64_t)faults.fault_addr[i]);
        if (faults.num_faults) r = -EIO;
    }
    return rc ? rc : r;
}
static int cache(FILE *log, int fd, const struct buffer *b, bool cpu, bool output)
{
    struct drm_sgpu_cache_sync sync = {.op_flags=
        (cpu ? SGPU_GEM_CACHESYNC_MODE_FOR_CPU : SGPU_GEM_CACHESYNC_MODE_FOR_GPU)
        | SGPU_GEM_CACHESYNC_TYPE_CPU_READ | SGPU_GEM_CACHESYNC_TYPE_CPU_WRITE
        | SGPU_GEM_CACHESYNC_TYPE_GPU_READ
        | (output ? SGPU_GEM_CACHESYNC_TYPE_GPU_WRITE : 0)};
    struct drm_amdgpu_gem_op op = {.handle=b->handle,
        .op=AMDGPU_GEM_OP_CACHESYNC, .value=(uintptr_t)&sync};
    fprintf(log,"cache_handle=%u flags=0x%x whole_bo=1\n", b->handle, sync.op_flags);
    return call(log,fd, cpu ? "CACHE_CPU" : "CACHE_GPU", DRM_IOCTL_AMDGPU_GEM_OP, &op);
}
static void preserve(int *rc, int next) { if (!*rc) *rc=next; }
static int release_buffer(FILE *log, int fd, struct buffer *bo, const char *prefix)
{
    int rc=0;
    if (bo->mapped) {
        struct drm_amdgpu_gem_va va={.handle=bo->handle,.operation=AMDGPU_VA_OP_UNMAP,
            .va_address=bo->va,.map_size=bo->bytes};
        preserve(&rc,call(log,fd,prefix,DRM_IOCTL_AMDGPU_GEM_VA,&va));
        bo->mapped=false;
    }
    if (bo->cpu!=MAP_FAILED) {
        errno=0;
        int raw=munmap((void*)bo->cpu,bo->bytes),error=errno;
        fprintf(log,"op=%s_MUNMAP raw=%d errno=%d\n",prefix,raw,error);
        preserve(&rc,raw ? (error ? -error:-EIO):0);
        bo->cpu=MAP_FAILED;
    }
    if (bo->handle) {
        struct drm_gem_close close_bo={.handle=bo->handle};
        preserve(&rc,call(log,fd,prefix,DRM_IOCTL_GEM_CLOSE,&close_bo));
        bo->handle=0;
    }
    return rc;
}
struct sgpu_submit_session {
    int fd;
    uint32_t context, list, steps;
    uint64_t seqno;
    struct buffer bo[4];
    struct sgpu_submit_request request;
    uint32_t baseline[262144/4];
    uint64_t alignment, va_max;
    bool pending, failed;
};
int sgpu_submit_session_open(const struct sgpu_submit_request *request,
                             struct sgpu_submit_session **out_session,
                             struct sgpu_submit_result *result)
{
    if (!out_session) return -EINVAL;
    *out_session=NULL;
    if (!result) return -EINVAL;
    *result=(struct sgpu_submit_result){.status=-EINVAL};
    if (!request || !request->log || !request->program || request->program_bytes!=BO_BYTES ||
        (request->descriptor && request->descriptor_bytes!=BO_BYTES) ||
        (!request->descriptor && request->descriptor_bytes) ||
        (request->output_va!=0x300080000ull && request->output_va!=0x300180000ull && request->output_va!=0x400180000ull) ||
        (request->program_va!=0x100040000ull && request->program_va!=0x100240000ull) ||
        (request->descriptor_va!=0x100050000ull && request->descriptor_va!=0x100150000ull) ||
        (request->target_index!=16 && request->target_index!=17 && request->target_index!=32) ||
        request->expected==sentinel || (request->clear_original && !request->split_metadata) ||
        (request->split_metadata && request->descriptor) ||
        (!request->ssbo_read && (request->ssbo_input_index || request->ssbo_rule || request->ssbo_inplace))) return -EINVAL;
    const uint32_t *program=request->program;
    uint32_t output_bytes=sgpu_submit_request_output_bytes(request);
    if (output_bytes!=BO_BYTES &&
        ((output_bytes!=131072 && output_bytes!=262144) || !request->ssbo_read || !request->ssbo_rule)) return -EINVAL;
    if (request->ssbo_inplace && (output_bytes!=BO_BYTES || request->ssbo_input_index!=16 || request->ssbo_rule)) return -EINVAL;
    if (request->ssbo_read) {
        if (request->target_index != 16 || request->split_metadata || request->descriptor)
            return -EINVAL;
        if (request->ssbo_rule && request->ssbo_input_index >= output_bytes/4) return -EINVAL;
        if (!sgpu_submit_exact_ssbo_program(request)) return -EINVAL; /* Reject mismatched calling convention before GPU. */
    }
    if (program[0x140/4]!=0x40140 || program[0x144/4]!=0x00100001 ||
        program[0x148/4] || program[0x14c/4]!=0x0003dfac) return -EINVAL;
    FILE *log=request->log;
    bool split_metadata=request->split_metadata, clear_original=request->clear_original;
    uint64_t output_va=request->output_va, program_va=request->program_va, descriptor_va=request->descriptor_va;
    uint32_t value=request->input, target_index=request->target_index;
    struct sgpu_submit_session *session=calloc(1,sizeof(*session));
    if (!session) { result->status=-ENOMEM; return -ENOMEM; }
    struct buffer *bo=session->bo;
    for (unsigned i=0;i<4;i++) bo[i].cpu=MAP_FAILED;
    int fd=open("/dev/dri/renderD128", O_RDWR|O_CLOEXEC);
    if (fd<0) { int error=errno;fprintf(log,"open_render_raw=%d errno=%d\n",fd,error);result->status=error ? -error:-EIO;free(session);return result->status; }
    int rc=0; uint32_t context=0, list=0;
    struct drm_amdgpu_info_device dev={0};
    if ((rc=query(log,fd, AMDGPU_INFO_DEV_INFO, &dev, sizeof(dev)))) goto out;
    fprintf(log,"device=0x%x chip_rev=0x%x family=%u va_min=0x%" PRIx64 " va_max=0x%" PRIx64 "\n",
        dev.device_id, dev.chip_rev, dev.family, (uint64_t)dev.virtual_address_offset,
        (uint64_t)dev.virtual_address_max);
    if (dev.device_id!=0x73a0 || dev.chip_rev!=0x02600200 || dev.family!=147) { rc=-ENODEV; goto out; }
    struct drm_amdgpu_info_hw_ip ip={0};
    struct drm_amdgpu_info iq={.query=AMDGPU_INFO_HW_IP_INFO,
        .query_hw_ip={.type=AMDGPU_HW_IP_COMPUTE}, .return_pointer=(uintptr_t)&ip,
        .return_size=sizeof(ip)};
    if ((rc=call(log,fd,"HW_IP_INFO",DRM_IOCTL_AMDGPU_INFO,&iq))) goto out;
    fprintf(log,"ip=%u instance=0 ring=1 available=0x%x ib_start_alignment=%u ib_size_alignment=%u\n",
        AMDGPU_HW_IP_COMPUTE,ip.available_rings,ip.ib_start_alignment,ip.ib_size_alignment);
    if (!(ip.available_rings&2) || !ip.ib_start_alignment || !ip.ib_size_alignment ||
        (IB_DWORDS*4)%ip.ib_size_alignment) { rc=-EINVAL; goto out; }
    uint64_t alignment=dev.virtual_address_alignment;
    long page=sysconf(_SC_PAGESIZE);
    if (page<=0 || !alignment || !dev.gart_page_size) {rc=-EINVAL; goto out;}
    if (alignment<dev.gart_page_size) alignment=dev.gart_page_size;
    if (alignment<(uint64_t)page) alignment=(uint64_t)page;
    if (alignment<ip.ib_start_alignment) alignment=ip.ib_start_alignment;
    union drm_amdgpu_ctx ctx={.in={.op=AMDGPU_CTX_OP_ALLOC_CTX,.priority=AMDGPU_CTX_PRIORITY_NORMAL}};
    if ((rc=call(log,fd,"CTX_ALLOC",DRM_IOCTL_AMDGPU_CTX,&ctx))) goto out;
    context=ctx.out.alloc.ctx_id;result->context=context;
    if ((rc=state(log,fd,context,"before",&result->before))) goto out;
    for (unsigned i=0;i<4;++i) {
        const uint64_t starts[]={0x08000000ull,output_va,program_va,descriptor_va};
        uint64_t cursor=starts[i];
        bo[i].bytes=i==1 ? output_bytes : BO_BYTES;
        if ((rc=sgpu_memory_layout(cursor,dev.virtual_address_max,alignment,bo[i].bytes,&bo[i].va))) goto out;
        union drm_amdgpu_gem_create create={.in={.bo_size=bo[i].bytes,.alignment=alignment,
            .domains=AMDGPU_GEM_DOMAIN_GTT,.domain_flags=AMDGPU_GEM_CREATE_CPU_ACCESS_REQUIRED}};
        if ((rc=call(log,fd,"GEM_CREATE",DRM_IOCTL_AMDGPU_GEM_CREATE,&create))) goto out;
        bo[i].handle=create.out.handle;result->handles[i]=bo[i].handle;
        fprintf(log,"bo=%u role=%s handle=%u va=0x%" PRIx64 " bytes=%u alignment=%" PRIu64 "\n",
            i,i==0 ? "ib":i==1 ? "output":i==2 ? "shader":"descriptor",bo[i].handle,bo[i].va,bo[i].bytes,alignment);
        union drm_amdgpu_gem_mmap mm={.in={.handle=bo[i].handle}};
        if ((rc=call(log,fd,"GEM_MMAP",DRM_IOCTL_AMDGPU_GEM_MMAP,&mm))) goto out;
        errno=0;
        bo[i].cpu=mmap(NULL,bo[i].bytes,PROT_READ|PROT_WRITE,MAP_SHARED,fd,(off_t)mm.out.addr_ptr);
        fprintf(log,"mmap_offset=0x%" PRIx64 " cpu=%p errno=%d\n",(uint64_t)mm.out.addr_ptr,(void*)bo[i].cpu,errno);
        if (bo[i].cpu==MAP_FAILED) {rc=-errno;goto out;}
        for (unsigned j=0;j<bo[i].bytes/4;++j) bo[i].cpu[j]=sentinel;
        struct drm_amdgpu_gem_va va={.handle=bo[i].handle,.operation=AMDGPU_VA_OP_MAP,
            .flags=AMDGPU_VM_PAGE_READABLE|AMDGPU_VM_PAGE_WRITEABLE|
                (i==0 || i==2 ? AMDGPU_VM_PAGE_EXECUTABLE : 0),.va_address=bo[i].va,.map_size=bo[i].bytes};
        fprintf(log,"va_flags=0x%x\n",va.flags);
        if ((rc=call(log,fd,"VA_MAP",DRM_IOCTL_AMDGPU_GEM_VA,&va))) goto out;
        bo[i].mapped=true;
    }
    uint64_t target=bo[1].va+target_index*4;
    for (unsigned i=0;i<IB_DWORDS;++i) bo[0].cpu[i]=PACKET3(PACKET3_NOP,0x3fff);
    memcpy((void*)bo[2].cpu,request->program,BO_BYTES);
    fprintf(log,"program_source=caller bytes=%u native_file_opened=0\n",BO_BYTES);
    /* Hypothesis: block +0x140 contains an address referring to itself.
     * Restrict to the observed template and same high-32 VA region. No ISA edits. */
    if (bo[2].cpu[0x140/4]!=0x40140 || bo[2].cpu[0x144/4]!=0x00100001 ||
        bo[2].cpu[0x148/4]!=0 || bo[2].cpu[0x14c/4]!=0x0003dfac) {rc=-EINVAL;goto out;}
    uint32_t original_program[BO_BYTES/4];
    memcpy(original_program,(const void*)bo[2].cpu,BO_BYTES);
    bo[2].cpu[0x140/4]=(uint32_t)(bo[2].va+0x140);
    unsigned program_changed=0;
    for (unsigned i=0;i<BO_BYTES/4;i++) {
        if (bo[2].cpu[i]!=original_program[i]) {
            ++program_changed;
            fprintf(log,"program_patch_offset=0x%x before=0x%08x after=0x%08x\n",i*4,original_program[i],bo[2].cpu[i]);
            if (i!=0x140/4) {rc=-EIO;goto out;}
        }
    }
    fprintf(log,"program_va=0x%" PRIx64 " pgm_lo=0x%08x user_data1=0x%08x program_changed_dwords=%u instruction_prefix_unchanged=1\n",
        bo[2].va,(uint32_t)(bo[2].va>>8),(uint32_t)(bo[2].va+0x140),program_changed);
    if (!request->descriptor) {
        /* Test whether the observed 16-byte raw-buffer descriptor is enough;
         * no other captured descriptor-pool bytes are imported in this mode. */
        for (unsigned i=0;i<BO_BYTES/4;i++) bo[3].cpu[i]=0;
        bo[3].cpu[0]=0x80000;bo[3].cpu[1]=3;
        bo[3].cpu[2]=output_bytes;bo[3].cpu[3]=0x30014fac;
        fprintf(log,"%s\n","descriptor_source=constructed_16_bytes rest_zero=1");
    } else {
        memcpy((void*)bo[3].cpu,request->descriptor,BO_BYTES);
        fprintf(log,"descriptor_source=caller bytes=%u native_file_opened=0\n",BO_BYTES);
    }
    if (bo[3].cpu[0]!=0x80000 || bo[3].cpu[1]!=3 || bo[3].cpu[2]!=output_bytes || bo[3].cpu[3]!=0x30014fac) {rc=-EINVAL;goto out;}
    /* Hypothesis: descriptor DWORD0/1 carry low/high address for this raw
     * descriptor (no stride bits set). Preserve all other bytes. */
    bo[3].cpu[0]=(uint32_t)bo[1].va;
    bo[3].cpu[1]=(uint32_t)(bo[1].va>>32);
    fprintf(log,"output_relocation=%u descriptor=%08x,%08x,%08x,%08x shader_bytes_unchanged=%u\n",
        output_va!=0x300080000ull,bo[3].cpu[0],bo[3].cpu[1],bo[3].cpu[2],bo[3].cpu[3],program_changed==0);
    fprintf(log,"descriptor_va=0x%" PRIx64 " user_data%u=0x%08x\n",bo[3].va,
        request->ssbo_read ? 2u:3u,(uint32_t)bo[3].va);
    uint64_t metadata_va=bo[2].va+0x140;
    if (split_metadata) {
        /* Copy only the observed 16-byte block into unused zeroed pool space.
         * Original mapping stays live even when its block is cleared. */
        metadata_va=bo[3].va+0x140;
        for (unsigned i=0;i<4;i++) {
            if (bo[3].cpu[0x140/4+i]) {rc=-EINVAL;goto out;}
            bo[3].cpu[0x140/4+i]=bo[2].cpu[0x140/4+i];
        }
        bo[3].cpu[0x140/4]=(uint32_t)metadata_va;
        if (clear_original)
            for (unsigned i=0;i<4;i++) bo[2].cpu[0x140/4+i]=0;
    }
    if (memcmp(original_program,(const void*)bo[2].cpu,0x140) ||
        memcmp(original_program+0x150/4,(const void*)(bo[2].cpu+0x150/4),BO_BYTES-0x150)) {rc=-EIO;goto out;}
    fprintf(log,"metadata_mode=%s metadata_va=0x%" PRIx64 " original_zeroed=%u program_outside_metadata_unchanged=1\n",
        split_metadata ? (clear_original ? "split-zero-original":"split"):"original",metadata_va,clear_original);
    for (unsigned i=0;i<4;i++)
        fprintf(log,"metadata_dw[%u]=0x%08x original_dw[%u]=0x%08x\n",i,
            (split_metadata ? bo[3].cpu:bo[2].cpu)[0x140/4+i],i,bo[2].cpu[0x140/4+i]);
    if ((rc=shader_ib(bo[0].cpu,value,bo[3].va,bo[2].va,metadata_va,request->skip_dispatch,request->ssbo_read))) goto out;
    fprintf(log,"target_va=0x%" PRIx64 " ib_bytes=%u ib_flags=0 syncobj=none fence=CS-seqno/WAIT_CS\n",target,IB_DWORDS*4);
    for (unsigned i=0;i<IB_DWORDS;++i) fprintf(log,"ib[%u]=0x%08x\n",i,bo[0].cpu[i]);
    for (unsigned i=0;i<output_bytes/4;++i) if (bo[1].cpu[i]!=sentinel) {rc=-EIO;goto out;}
    if (request->ssbo_read) {
        bo[1].cpu[request->ssbo_input_index]=value;
        fprintf(log,"ssbo_seed index=%u value=%08x calling_convention=descriptor_ud2_rsrc2_6\n",request->ssbo_input_index,value);
        fprintf(log,"negative_control=PASS %s\n",request->ssbo_inplace ?
            "output_target_seeded_rest_sentinel_before_submit":"output_sentinel_input_seeded_before_submit");
    } else fprintf(log,"%s\n","negative_control=PASS output_all_sentinel_before_submit");
    struct drm_amdgpu_bo_list_entry entries[4]={{.bo_handle=bo[0].handle},{.bo_handle=bo[1].handle},{.bo_handle=bo[2].handle},{.bo_handle=bo[3].handle}};
    union drm_amdgpu_bo_list bl={.in={.operation=AMDGPU_BO_LIST_OP_CREATE,.bo_number=4,
        .bo_info_size=sizeof(entries[0]),.bo_info_ptr=(uintptr_t)entries}};
    if ((rc=call(log,fd,"BO_LIST_CREATE",DRM_IOCTL_AMDGPU_BO_LIST,&bl))) goto out;
    list=bl.out.list_handle;result->bo_list=list;
    fprintf(log,"bo_list=%u count=4 entries=%u:0,%u:0 plus_shader=3:0,descriptor=4:0 entry_size=%zu\n",list,bo[0].handle,bo[1].handle,sizeof(entries[0]));
    session->fd=fd; session->context=context; session->list=list;
    session->alignment=alignment; session->va_max=dev.virtual_address_max;
    session->request=*request;
    session->request.program=NULL; session->request.descriptor=NULL;
    result->prepared=true; result->status=0;
    *out_session=session;
    fprintf(log,"session_open=PASS context=%u bo_list=%u uploads=1 output_seeded_once=1\n",context,list);
    return 0;
out:
    session->fd=fd; session->context=context; session->list=list;
    session->request=*request;
    result->status=rc;
    return sgpu_submit_session_close(session,result);
}
int sgpu_submit_session_step(struct sgpu_submit_session *session,
                             uint32_t input, uint32_t expected, bool skip_dispatch,
                             struct sgpu_submit_result *result)
{
    if (!result) return -EINVAL;
    *result=(struct sgpu_submit_result){.status=-EINVAL};
    if (!session) return -EINVAL;
    if (session->failed || session->pending) {result->status=-EIO;return -EIO;}
    if (session->steps==UINT32_MAX || expected==sentinel ||
        (session->request.ssbo_read && input!=session->request.input)) return -EINVAL;
    const struct sgpu_submit_request *request=&session->request;
    int fd=session->fd, rc=0;
    uint32_t context=session->context, list=session->list;
    struct buffer *bo=session->bo;
    FILE *log=request->log;
    uint32_t output_bytes=bo[1].bytes, target_index=request->target_index;
    uint32_t value=request->input;
    bool completed=false, verified=false;
    result->context=context; result->bo_list=list;
    for (unsigned i=0;i<4;i++) result->handles[i]=bo[i].handle;
    fprintf(log,"session_step=%u context=%u bo_list=%u handles=%u,%u,%u,%u output_cpu_writes=0 previous=%08x\n",
        ++session->steps,context,list,bo[0].handle,bo[1].handle,bo[2].handle,bo[3].handle,bo[1].cpu[target_index]);
    if ((rc=state(log,fd,context,"before",&result->before))) goto after;
    if (session->steps>1 && (rc=cache(log,fd,&bo[0],true,false))) goto after;
    for (unsigned i=0;i<IB_DWORDS;i++) bo[0].cpu[i]=PACKET3(PACKET3_NOP,0x3fff);
    uint64_t metadata_va=(request->split_metadata ? bo[3].va:bo[2].va)+0x140;
    if ((rc=shader_ib(bo[0].cpu,input,bo[3].va,bo[2].va,metadata_va,skip_dispatch,request->ssbo_read))) goto after;
    for (unsigned i=0;i<IB_DWORDS;i++) fprintf(log,"ib[%u]=0x%08x\n",i,bo[0].cpu[i]);
    memcpy(session->baseline,(const void*)bo[1].cpu,output_bytes);
    if ((rc=cache(log,fd,&bo[0],false,false)) || (rc=cache(log,fd,&bo[1],false,true))) goto after;
    if ((rc=cache(log,fd,&bo[2],false,false)) || (rc=cache(log,fd,&bo[3],false,false))) goto after;
    struct drm_amdgpu_cs_chunk_ib ib={.va_start=bo[0].va,.ib_bytes=IB_DWORDS*4,.ip_type=AMDGPU_HW_IP_COMPUTE,.ring=1};
    struct drm_amdgpu_cs_chunk chunk={.chunk_id=AMDGPU_CHUNK_ID_IB,.length_dw=sizeof(ib)/4,.chunk_data=(uintptr_t)&ib};
    uint64_t pointers[]={(uintptr_t)&chunk};
    union drm_amdgpu_cs cs={.in={.ctx_id=context,.bo_list_handle=list,.num_chunks=1,.chunks=(uintptr_t)pointers}};
    fprintf(log,"context=%u cs_flags=0 num_chunks=1 chunk_id=%u length_dw=%u chunks_ptr=0x%" PRIx64
        " chunk_ptr=0x%" PRIx64 " data_ptr=0x%" PRIx64 "\n",context,chunk.chunk_id,chunk.length_dw,
        (uint64_t)cs.in.chunks,pointers[0],(uint64_t)chunk.chunk_data);
    result->prepared=true;
    rc=call_recorded(log,fd,"CS_SUBMIT",DRM_IOCTL_AMDGPU_CS,&cs,&result->cs);
    if (rc) goto after;
    session->pending=true;result->seqno=cs.out.handle;
    fprintf(log,"cs_seqno=%" PRIu64 "\n",(uint64_t)cs.out.handle);
    if (!cs.out.handle || cs.out.handle<=session->seqno) {rc=-EIO;goto after;}
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC,&now)) {rc=-errno;goto after;}
    union drm_amdgpu_wait_cs wait={.in={.handle=cs.out.handle,
        .timeout=(uint64_t)now.tv_sec*1000000000+now.tv_nsec+2000000000,
        .ip_type=AMDGPU_HW_IP_COMPUTE,.ring=1,.ctx_id=context}};
    fprintf(log,"wait_absolute_ns=%" PRIu64 "\n",(uint64_t)wait.in.timeout);
    rc=call_recorded(log,fd,"WAIT_CS",DRM_IOCTL_AMDGPU_WAIT_CS,&wait,&result->wait);
    result->wait_status=wait.out.status;
    fprintf(log,"wait_union_raw=0x%" PRIx64 " status_valid=%u\n",(uint64_t)wait.out.status,rc==0);
    if (rc) goto after;
    if (wait.out.status) {rc=-ETIMEDOUT;goto after;}
    session->pending=false;completed=true;
    if ((rc=cache(log,fd,&bo[1],true,true))) goto after;
    session->seqno=cs.out.handle;
    unsigned changed=0, bad_guards=0;
    for (unsigned i=0;i<output_bytes/4;++i) {
        uint32_t actual=bo[1].cpu[i];
        uint32_t baseline=session->baseline[i];
        if (actual!=baseline) ++changed;
        if (i!=target_index && actual!=baseline) ++bad_guards;
    }
    fprintf(log,"readback=0x%08x expected=0x%08x changed_words=%u bad_guards=%u\n",
        bo[1].cpu[target_index],expected,changed,bad_guards);
    fprintf(log,"guard_scan_bytes=%u guard_scan_words=%u\n",output_bytes,output_bytes/4);
    result->readback_valid=true;result->readback=bo[1].cpu[target_index];
    result->changed_words=changed;result->bad_guards=bad_guards;
    if (request->ssbo_read && !request->ssbo_inplace) fprintf(log,"ssbo_input_readback=%08x expected=%08x\n",bo[1].cpu[request->ssbo_input_index],value);
    verified=bo[1].cpu[target_index]==expected && changed==1 && !bad_guards;
    if (skip_dispatch) {
        bool control=bo[1].cpu[target_index]==session->baseline[target_index] && changed==0 && !bad_guards;
        fprintf(log,"no_dispatch_control=%s expected_previous=0x%08x\n",control ? "PASS":"FAIL",session->baseline[target_index]);
        if (!control) rc=-EIO;
    } else if (!verified) rc=-EIO;
after:
    preserve(&rc,state(log,fd,context,"after",&result->after));
    if (rc) session->failed=true;
    result->status=rc; result->fence_completed=completed; result->memory_effect_verified=verified;
    fprintf(log,"result=%s status=%d fence_completed=%u memory_effect_verified=%u session_live=1\n",
        rc ? "FAIL":"PASS",rc,completed,verified);
    return rc;
}
static void session_result_resources(const struct sgpu_submit_session *session,
                                     struct sgpu_submit_result *result)
{
    result->context=session->context;
    result->bo_list=session->list;
    result->seqno=session->seqno;
    for (unsigned i=0;i<4;i++) result->handles[i]=session->bo[i].handle;
}
int sgpu_submit_session_rebind_program(struct sgpu_submit_session *session,
                                       const struct sgpu_submit_request *request,
                                       struct sgpu_submit_result *result)
{
    if (!result) return -EINVAL;
    *result=(struct sgpu_submit_result){.status=-EINVAL};
    if (!session) return -EINVAL;
    session_result_resources(session,result);
    int rc=sgpu_submit_validate_rebind(&session->request,request,session->steps,
        session->seqno,session->pending,session->failed);
    FILE *log=session->request.log;
    if (rc) {
        fprintf(log,"session_rebind=REJECT rc=%d validation_before_ioctl=1 program_unchanged=1\n",rc);
        result->status=rc;
        return rc;
    }
    struct buffer *program=&session->bo[2];
    fprintf(log,"session_rebind_begin after_seqno=%" PRIu64
        " context=%u bo_list=%u shader_handle=%u data_handle=%u\n",
        session->seqno,session->context,session->list,program->handle,session->bo[1].handle);
    rc=cache(log,session->fd,program,true,false);
    if (rc) goto failed;
    memcpy((void*)program->cpu,request->program,BO_BYTES);
    program->cpu[0x140/4]=(uint32_t)(program->va+0x140);
    for (unsigned i=0;i<BO_BYTES/4;i++) {
        uint32_t expected=i==0x140/4 ? (uint32_t)(program->va+0x140):request->program[i];
        if (program->cpu[i]!=expected) {rc=-EIO;goto failed;}
    }
    if ((rc=cache(log,session->fd,program,false,false))) goto failed;
    session->request=*request;
    session->request.program=NULL;
    session->request.descriptor=NULL;
    result->prepared=true;
    result->program_rebound=true;
    result->status=0;
    fprintf(log,"session_rebind=PASS after_seqno=%" PRIu64
        " same_context=1 same_bo_list=1 same_data_bo=1 output_cpu_writes=0 program_patch_dwords=1\n",
        session->seqno);
    return 0;
failed:
    session->failed=true;
    result->status=rc;
    fprintf(log,"session_rebind=FAIL rc=%d session_poisoned=1\n",rc);
    return rc;
}

int sgpu_submit_session_rebind_data(struct sgpu_submit_session *session,
                                    const struct sgpu_submit_request *request,
                                    struct sgpu_submit_result *result)
{
    if (!result) return -EINVAL;
    *result=(struct sgpu_submit_result){.status=-EINVAL};
    if (!session) return -EINVAL;
    session_result_resources(session,result);
    int rc=sgpu_submit_validate_data_rebind(&session->request,request,session->steps,
        session->seqno,session->pending,session->failed);
    FILE *log=session->request.log;
    if (rc) {
        fprintf(log,"session_data_rebind=REJECT rc=%d validation_before_ioctl=1 resources_unchanged=1\n",rc);
        result->status=rc;
        return rc;
    }

    /* The validator checks the supported program family. Compare the exact
     * live upload as well so this API cannot combine a resource switch with a
     * hidden program change. The only upload-time patch is metadata +0x140. */
    for (unsigned i=0;i<BO_BYTES/4;i++) {
        uint32_t expected=i==0x140/4 ?
            (uint32_t)(session->bo[2].va+0x140):request->program[i];
        if (session->bo[2].cpu[i]!=expected) {
            fprintf(log,"session_data_rebind=REJECT rc=%d validation_before_ioctl=1 program_unchanged=0 mismatch_dw=%u\n",
                -ENOTSUP,i);
            result->status=-ENOTSUP;
            return -ENOTSUP;
        }
    }

    struct buffer next={.bytes=BO_BYTES,.cpu=MAP_FAILED};
    uint32_t next_list=0;
    bool descriptor_patched=false;
    uint32_t old_descriptor[4];
    fprintf(log,"session_data_rebind_begin after_seqno=%" PRIu64
        " context=%u old_bo_list=%u old_data_handle=%u old_data_va=0x%" PRIx64
        " requested_data_va=0x%" PRIx64 "\n",session->seqno,session->context,
        session->list,session->bo[1].handle,session->bo[1].va,request->output_va);

    if ((rc=sgpu_memory_layout(request->output_va,session->va_max,session->alignment,
                               next.bytes,&next.va)) || next.va!=request->output_va) {
        if (!rc) rc=-ENOTSUP;
        goto failed;
    }
    union drm_amdgpu_gem_create create={.in={.bo_size=next.bytes,
        .alignment=session->alignment,.domains=AMDGPU_GEM_DOMAIN_GTT,
        .domain_flags=AMDGPU_GEM_CREATE_CPU_ACCESS_REQUIRED}};
    if ((rc=call(log,session->fd,"REBIND_GEM_CREATE",DRM_IOCTL_AMDGPU_GEM_CREATE,&create)))
        goto failed;
    next.handle=create.out.handle;
    union drm_amdgpu_gem_mmap mmap_bo={.in={.handle=next.handle}};
    if ((rc=call(log,session->fd,"REBIND_GEM_MMAP",DRM_IOCTL_AMDGPU_GEM_MMAP,&mmap_bo)))
        goto failed;
    errno=0;
    next.cpu=mmap(NULL,next.bytes,PROT_READ|PROT_WRITE,MAP_SHARED,session->fd,
                  (off_t)mmap_bo.out.addr_ptr);
    fprintf(log,"rebind_mmap_offset=0x%" PRIx64 " cpu=%p errno=%d\n",
        (uint64_t)mmap_bo.out.addr_ptr,(void*)next.cpu,errno);
    if (next.cpu==MAP_FAILED) {rc=errno ? -errno:-EIO;goto failed;}
    for (unsigned i=0;i<next.bytes/4;i++) next.cpu[i]=sentinel;
    next.cpu[request->ssbo_input_index]=request->input;
    struct drm_amdgpu_gem_va map={.handle=next.handle,.operation=AMDGPU_VA_OP_MAP,
        .flags=AMDGPU_VM_PAGE_READABLE|AMDGPU_VM_PAGE_WRITEABLE,
        .va_address=next.va,.map_size=next.bytes};
    if ((rc=call(log,session->fd,"REBIND_VA_MAP",DRM_IOCTL_AMDGPU_GEM_VA,&map)))
        goto failed;
    next.mapped=true;
    if ((rc=cache(log,session->fd,&next,false,true))) goto failed;

    struct drm_amdgpu_bo_list_entry entries[4]={{.bo_handle=session->bo[0].handle},
        {.bo_handle=next.handle},{.bo_handle=session->bo[2].handle},
        {.bo_handle=session->bo[3].handle}};
    union drm_amdgpu_bo_list list_create={.in={.operation=AMDGPU_BO_LIST_OP_CREATE,
        .bo_number=4,.bo_info_size=sizeof(entries[0]),.bo_info_ptr=(uintptr_t)entries}};
    if ((rc=call(log,session->fd,"REBIND_BO_LIST_CREATE",DRM_IOCTL_AMDGPU_BO_LIST,
                 &list_create))) goto failed;
    next_list=list_create.out.list_handle;

    struct buffer *descriptor=&session->bo[3];
    if ((rc=cache(log,session->fd,descriptor,true,false))) goto failed;
    for (unsigned i=0;i<4;i++) old_descriptor[i]=descriptor->cpu[i];
    if (old_descriptor[0]!=(uint32_t)session->bo[1].va ||
        old_descriptor[1]!=(uint32_t)(session->bo[1].va>>32) ||
        old_descriptor[2]!=BO_BYTES || old_descriptor[3]!=0x30014fac) {
        rc=-EIO;
        goto failed;
    }
    descriptor->cpu[0]=(uint32_t)next.va;
    descriptor->cpu[1]=(uint32_t)(next.va>>32);
    descriptor_patched=true;
    if ((rc=cache(log,session->fd,descriptor,false,false))) goto failed;

    struct buffer old_data=session->bo[1];
    uint32_t old_list=session->list;
    session->bo[1]=next;
    next=(struct buffer){.cpu=MAP_FAILED};
    session->list=next_list;
    session->request=*request;
    session->request.program=NULL;
    session->request.descriptor=NULL;
    session_result_resources(session,result);
    result->prepared=true;
    result->data_rebound=true;
    result->descriptor_rebound=true;
    result->bo_list_rebound=true;

    union drm_amdgpu_bo_list list_destroy={.in={.operation=AMDGPU_BO_LIST_OP_DESTROY,
        .list_handle=old_list}};
    preserve(&rc,call(log,session->fd,"REBIND_OLD_BO_LIST_DESTROY",
                      DRM_IOCTL_AMDGPU_BO_LIST,&list_destroy));
    preserve(&rc,release_buffer(log,session->fd,&old_data,"REBIND_OLD_DATA_RELEASE"));
    if (rc) {
        session->failed=true;
        result->status=rc;
        fprintf(log,"session_data_rebind=FAIL rc=%d committed=1 session_poisoned=1\n",rc);
        return rc;
    }
    result->status=0;
    fprintf(log,"session_data_rebind=PASS after_seqno=%" PRIu64
        " same_context=1 same_ib_bo=1 same_shader_bo=1 same_descriptor_bo=1"
        " data_bo_changed=1 bo_list_changed=1 descriptor_patch_dwords=2 seed_once=%08x\n",
        session->seqno,request->input);
    return 0;

failed:
    if (descriptor_patched) {
        for (unsigned i=0;i<4;i++) session->bo[3].cpu[i]=old_descriptor[i];
        preserve(&rc,cache(log,session->fd,&session->bo[3],false,false));
    }
    if (next_list) {
        union drm_amdgpu_bo_list destroy={.in={.operation=AMDGPU_BO_LIST_OP_DESTROY,
            .list_handle=next_list}};
        preserve(&rc,call(log,session->fd,"REBIND_NEW_BO_LIST_DESTROY",
                          DRM_IOCTL_AMDGPU_BO_LIST,&destroy));
    }
    preserve(&rc,release_buffer(log,session->fd,&next,"REBIND_NEW_DATA_RELEASE"));
    session->failed=true;
    result->status=rc;
    fprintf(log,"session_data_rebind=FAIL rc=%d committed=0 session_poisoned=1\n",rc);
    return rc;
}
int sgpu_submit_session_close(struct sgpu_submit_session *session,
                              struct sgpu_submit_result *result)
{
    if (!session || !result) return -EINVAL;
    int rc=result->status;
    int fd=session->fd;
    uint32_t context=session->context, list=session->list;
    struct buffer *bo=session->bo;
    FILE *log=session->request.log;
    if (session->pending) {
        fprintf(log,"%s\n","completion_unproven=1 skipping_explicit_resource_teardown kernel_fd_release_owns_retirement");
        result->retirement_deferred=true;
        for (unsigned i=0;i<4;i++) if (bo[i].cpu!=MAP_FAILED) {
            errno=0;int r=munmap((void*)bo[i].cpu,bo[i].bytes);
            fprintf(log,"pending_munmap=%d errno=%d\n",r,errno);preserve(&rc,r ? -errno:0);
        }
    } else {
        if (list) {union drm_amdgpu_bo_list b={.in={.operation=AMDGPU_BO_LIST_OP_DESTROY,.list_handle=list}};
            preserve(&rc,call(log,fd,"BO_LIST_DESTROY",DRM_IOCTL_AMDGPU_BO_LIST,&b));}
        for (unsigned i=0;i<4;++i) {
            if (bo[i].mapped) {struct drm_amdgpu_gem_va v={.handle=bo[i].handle,.operation=AMDGPU_VA_OP_UNMAP,
                .va_address=bo[i].va,.map_size=bo[i].bytes};preserve(&rc,call(log,fd,"VA_UNMAP",DRM_IOCTL_AMDGPU_GEM_VA,&v));}
            if (bo[i].cpu!=MAP_FAILED) {errno=0;int r=munmap((void*)bo[i].cpu,bo[i].bytes);fprintf(log,"munmap=%d errno=%d\n",r,errno);preserve(&rc,r ? -errno:0);}
            if (bo[i].handle) {struct drm_gem_close c={.handle=bo[i].handle};preserve(&rc,call(log,fd,"GEM_CLOSE",DRM_IOCTL_GEM_CLOSE,&c));}
        }
        if (context) {union drm_amdgpu_ctx c={.in={.op=AMDGPU_CTX_OP_FREE_CTX,.ctx_id=context}};preserve(&rc,call(log,fd,"CTX_FREE",DRM_IOCTL_AMDGPU_CTX,&c));}
    }
    errno=0;int closed=close(fd);int close_error=errno;
    fprintf(log,"close=%d errno=%d\n",closed,close_error);preserve(&rc,closed ? -close_error:0);
    result->fd_closed=closed==0;
    result->status=rc;
    fprintf(log,"session_close status=%d steps=%u\n",rc,session->steps);
    free(session);
    return rc;
}
int sgpu_submit_run(const struct sgpu_submit_request *request, struct sgpu_submit_result *result)
{
    struct sgpu_submit_session *session=NULL;
    int rc=sgpu_submit_session_open(request,&session,result);
    if (rc) return rc;
    if (request->submit) result->status=sgpu_submit_session_step(session,request->input,request->expected,request->skip_dispatch,result);
    else fprintf(request->log,"prepared=PASS CS_not_called\n");
    /* Close preserves a failure returned by the step. */
    return sgpu_submit_session_close(session,result);
}
