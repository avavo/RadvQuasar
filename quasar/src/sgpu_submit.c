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
int sgpu_submit_run(const struct sgpu_submit_request *request, struct sgpu_submit_result *result)
{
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
        (!request->ssbo_read && (request->ssbo_input_index || request->ssbo_rule))) return -EINVAL;
    const uint32_t *program=request->program;
    uint32_t output_bytes=request->output_bytes ? request->output_bytes : BO_BYTES;
    if (output_bytes!=BO_BYTES &&
        ((output_bytes!=131072 && output_bytes!=262144) || !request->ssbo_read || !request->ssbo_rule)) return -EINVAL;
    if (request->ssbo_read) {
        if (request->target_index != 16 || request->split_metadata || request->descriptor)
            return -EINVAL;
        uint32_t reference[BO_BYTES/4];
        bool matched=false;
        if (request->ssbo_rule && request->ssbo_input_index >= output_bytes/4) return -EINVAL;
        for (uint32_t c=1;c<=2;c++) {
            int emit_rc = request->ssbo_rule ?
                sgpu_program_emit_ssbo_add_resource(reference,sizeof(reference),c,request->ssbo_input_index * 4,output_bytes) :
                sgpu_program_emit_ssbo_add_index(reference,sizeof(reference),c,request->ssbo_input_index);
            if (!emit_rc &&
                !memcmp(reference,program,BO_BYTES)) matched=true;
        }
        if (!matched) return -EINVAL; /* Reject mismatched calling convention before GPU. */
    }
    if (program[0x140/4]!=0x40140 || program[0x144/4]!=0x00100001 ||
        program[0x148/4] || program[0x14c/4]!=0x0003dfac) return -EINVAL;
    FILE *log=request->log;
    bool submit=request->submit, split_metadata=request->split_metadata, clear_original=request->clear_original;
    uint64_t output_va=request->output_va, program_va=request->program_va, descriptor_va=request->descriptor_va;
    uint32_t value=request->input, expected=request->expected, target_index=request->target_index;
    int fd=open("/dev/dri/renderD128", O_RDWR|O_CLOEXEC);
    if (fd<0) { int error=errno;fprintf(log,"open_render_raw=%d errno=%d\n",fd,error);result->status=error ? -error:-EIO;return result->status; }
    int rc=0; uint32_t context=0, list=0;
    bool pending=false, completed=false, verified=false;
    struct buffer bo[4]={{.cpu=MAP_FAILED},{.cpu=MAP_FAILED},{.cpu=MAP_FAILED},{.cpu=MAP_FAILED}};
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
        fprintf(log,"negative_control=PASS output_sentinel_input_seeded_before_submit\n");
    } else fprintf(log,"%s\n","negative_control=PASS output_all_sentinel_before_submit");
    struct drm_amdgpu_bo_list_entry entries[4]={{.bo_handle=bo[0].handle},{.bo_handle=bo[1].handle},{.bo_handle=bo[2].handle},{.bo_handle=bo[3].handle}};
    union drm_amdgpu_bo_list bl={.in={.operation=AMDGPU_BO_LIST_OP_CREATE,.bo_number=4,
        .bo_info_size=sizeof(entries[0]),.bo_info_ptr=(uintptr_t)entries}};
    if ((rc=call(log,fd,"BO_LIST_CREATE",DRM_IOCTL_AMDGPU_BO_LIST,&bl))) goto out;
    list=bl.out.list_handle;result->bo_list=list;
    fprintf(log,"bo_list=%u count=4 entries=%u:0,%u:0 plus_shader=3:0,descriptor=4:0 entry_size=%zu\n",list,bo[0].handle,bo[1].handle,sizeof(entries[0]));
    if ((rc=cache(log,fd,&bo[0],false,false)) || (rc=cache(log,fd,&bo[1],false,true))) goto out;
    if ((rc=cache(log,fd,&bo[2],false,false)) || (rc=cache(log,fd,&bo[3],false,false))) goto out;
    struct drm_amdgpu_cs_chunk_ib ib={.va_start=bo[0].va,.ib_bytes=IB_DWORDS*4,.ip_type=AMDGPU_HW_IP_COMPUTE,.ring=1};
    struct drm_amdgpu_cs_chunk chunk={.chunk_id=AMDGPU_CHUNK_ID_IB,.length_dw=sizeof(ib)/4,.chunk_data=(uintptr_t)&ib};
    uint64_t pointers[]={(uintptr_t)&chunk};
    union drm_amdgpu_cs cs={.in={.ctx_id=context,.bo_list_handle=list,.num_chunks=1,.chunks=(uintptr_t)pointers}};
    fprintf(log,"context=%u cs_flags=0 num_chunks=1 chunk_id=%u length_dw=%u chunks_ptr=0x%" PRIx64
        " chunk_ptr=0x%" PRIx64 " data_ptr=0x%" PRIx64 "\n",context,chunk.chunk_id,chunk.length_dw,
        (uint64_t)cs.in.chunks,pointers[0],(uint64_t)chunk.chunk_data);
    result->prepared=true;
    if (!submit) {fprintf(log,"%s\n","prepared=PASS CS_not_called");goto out;}
    rc=call_recorded(log,fd,"CS_SUBMIT",DRM_IOCTL_AMDGPU_CS,&cs,&result->cs);
    if (rc) goto after;
    pending=true;result->seqno=cs.out.handle;
    fprintf(log,"cs_seqno=%" PRIu64 "\n",(uint64_t)cs.out.handle);
    if (!cs.out.handle) {rc=-EIO;goto after;}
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
    pending=false;completed=true;
    if ((rc=cache(log,fd,&bo[1],true,true))) goto after;
    unsigned changed=0, bad_guards=0;
    for (unsigned i=0;i<output_bytes/4;++i) {
        uint32_t actual=bo[1].cpu[i];
        uint32_t baseline=request->ssbo_read && i==request->ssbo_input_index ? value:sentinel;
        if (actual!=baseline) ++changed;
        if (i!=target_index && actual!=baseline) ++bad_guards;
    }
    fprintf(log,"readback=0x%08x expected=0x%08x changed_words=%u bad_guards=%u\n",
        bo[1].cpu[target_index],expected,changed,bad_guards);
    fprintf(log,"guard_scan_bytes=%u guard_scan_words=%u\n",output_bytes,output_bytes/4);
    result->readback_valid=true;result->readback=bo[1].cpu[target_index];
    result->changed_words=changed;result->bad_guards=bad_guards;
    if (request->ssbo_read) fprintf(log,"ssbo_input_readback=%08x expected=%08x\n",bo[1].cpu[request->ssbo_input_index],value);
    verified=bo[1].cpu[target_index]==expected && changed==1 && !bad_guards;
    if (request->skip_dispatch) {
        bool control=bo[1].cpu[target_index]==sentinel && changed==0 && !bad_guards;
        fprintf(log,"no_dispatch_control=%s expected_sentinel=0x%08x\n",control ? "PASS":"FAIL",sentinel);
        if (!control) rc=-EIO;
    } else if (!verified) rc=-EIO;
after:
    preserve(&rc,state(log,fd,context,"after",&result->after));
out:
    if (pending) {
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
    fprintf(log,"result=%s status=%d fence_completed=%u memory_effect_verified=%u shader_attempted=1\n",rc ? "FAIL":"PASS",rc,completed,verified);
    result->status=rc;result->fence_completed=completed;result->memory_effect_verified=verified;
    return rc;
}
