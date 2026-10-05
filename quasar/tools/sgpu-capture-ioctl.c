/* In-process capture of our own controlled workload, never a replay tool.
 * Interposes SGPU ioctls, uses direct syscalls for read-only BO snapshots.
 * Keep raw driver return/errno intact unless SGPU_CAPTURE_BLOCK_CS=1 explicitly
 * selects a dry capture: every captured CS is refused before its kernel ioctl.
 * Run only with the reference executable, never inject into a game. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <pthread.h>
#include <sgpu_drm.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
struct mapping {int fd; struct drm_amdgpu_gem_va va;};
static struct mapping maps[4096];
static unsigned used, sequence, blocked_submits;
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
int quasar_capture_block_cs_count(void)
{
    const char *mode=getenv("SGPU_CAPTURE_BLOCK_CS");
    if(!mode || strcmp(mode,"1")) return -1;
    pthread_mutex_lock(&lock);
    int count=(int)blocked_submits;
    pthread_mutex_unlock(&lock);
    return count;
}
int quasar_capture_block_cs_ip_mask(void)
{
    const char *mode=getenv("SGPU_CAPTURE_BLOCK_CS");
    if(!mode || strcmp(mode,"1")) return 0;
    const char *ip=getenv("SGPU_CAPTURE_BLOCK_IP");
    if(!ip || !ip[0]) return 0x7fffffff;
    if(!strcmp(ip,"compute")) return 1 << AMDGPU_HW_IP_COMPUTE;
    return 0;
}
static void dump(int fd,unsigned seq,unsigned slot,const struct drm_amdgpu_gem_va *v)
{
    const char *dir=getenv("SGPU_CAPTURE_DIR");
    if(!dir || !v->map_size || v->map_size>16*1024*1024) return;
    union drm_amdgpu_gem_mmap mm={.in={.handle=v->handle}};
    errno=0;int r=(int)syscall(SYS_ioctl,fd,DRM_IOCTL_AMDGPU_GEM_MMAP,&mm);
    fprintf(stderr,"capture_mmap handle=%u raw=%d errno=%d offset=%" PRIx64 "\n",v->handle,r,errno,(uint64_t)mm.out.addr_ptr);
    if(r) return;
    errno=0;void *p=mmap(NULL,v->map_size,PROT_READ,MAP_SHARED,fd,(off_t)(mm.out.addr_ptr+v->offset_in_bo));
    fprintf(stderr,"capture_cpu handle=%u ptr=%p errno=%d\n",v->handle,p,errno);
    if(p==MAP_FAILED) return;
    char path[1024];snprintf(path,sizeof(path),"%s/cs-%03u-map-%03u-h%u-va%" PRIx64 ".bin",dir,seq,slot,v->handle,(uint64_t)v->va_address);
    FILE *f=fopen(path,"wbx");
    if(f) {size_t n=fwrite(p,1,v->map_size,f);int close_result=fclose(f);fprintf(stderr,"capture_file=%s bytes=%zu close=%d\n",path,n,close_result);}
    else fprintf(stderr,"capture_file_failed=%s errno=%d\n",path,errno);
    munmap(p,v->map_size);
}
int ioctl(int fd,int request,...)
{
    va_list ap;va_start(ap,request);void *arg=va_arg(ap,void*);va_end(ap);
    unsigned long req=(unsigned int)request;
    /* Target only DRM group; other calls pass through without touching arg. */
    if(_IOC_TYPE(req)!='d') return (int)syscall(SYS_ioctl,fd,req,arg);
    pthread_mutex_lock(&lock);
    struct drm_amdgpu_gem_va va={0};
    bool is_va=_IOC_NR(req)==_IOC_NR(DRM_IOCTL_AMDGPU_GEM_VA) && _IOC_SIZE(req)>=sizeof(va);
    if(is_va) va=*(struct drm_amdgpu_gem_va*)arg;
    unsigned seq=0;
    if(req==DRM_IOCTL_AMDGPU_CS) {
        seq=++sequence;union drm_amdgpu_cs *cs=arg;
        fprintf(stderr,"capture_cs=%u fd=%d context=%u bo_list=%u chunks=%u flags=%x\n",seq,fd,cs->in.ctx_id,cs->in.bo_list_handle,cs->in.num_chunks,cs->in.flags);
        if(cs->in.num_chunks<=64) for(unsigned i=0;i<cs->in.num_chunks;i++) {
            struct drm_amdgpu_cs_chunk *c=(void*)(uintptr_t)((uint64_t*)(uintptr_t)cs->in.chunks)[i];
            fprintf(stderr,"chunk=%u id=%u dw=%u\n",i,c->chunk_id,c->length_dw);
            if(c->length_dw<=256) for(unsigned j=0;j<c->length_dw;j++) fprintf(stderr,"chunk_data[%u,%u]=%08x\n",i,j,((uint32_t*)(uintptr_t)c->chunk_data)[j]);
            if(c->chunk_id==AMDGPU_CHUNK_ID_IB && c->length_dw>=8) {
                struct drm_amdgpu_cs_chunk_ib *ib=(void*)(uintptr_t)c->chunk_data;
                fprintf(stderr,"IB va=%" PRIx64 " bytes=%u flags=%x ip=%u instance=%u ring=%u\n",(uint64_t)ib->va_start,ib->ib_bytes,ib->flags,ib->ip_type,ib->ip_instance,ib->ring);
            }
            if(c->chunk_id==AMDGPU_CHUNK_ID_BO_HANDLES && c->length_dw>=6) {
                struct drm_amdgpu_bo_list_in *b=(void*)(uintptr_t)c->chunk_data;
                fprintf(stderr,"inline_bo_list count=%u stride=%u\n",b->bo_number,b->bo_info_size);
                if(b->bo_number<=4096 && b->bo_info_size==8) for(unsigned j=0;j<b->bo_number;j++) {
                    struct drm_amdgpu_bo_list_entry *e=(void*)(uintptr_t)b->bo_info_ptr;
                    fprintf(stderr,"list_entry=%u handle=%u priority=%u\n",j,e[j].bo_handle,e[j].bo_priority);
                }
            }
        }
        uint64_t total=0;
        for(unsigned i=0;i<used;i++) if(maps[i].fd==fd && maps[i].va.handle) {
            struct drm_amdgpu_gem_va *m=&maps[i].va;
            fprintf(stderr,"map=%u handle=%u va=%" PRIx64 " size=%" PRIu64 " bo_offset=%" PRIu64 " flags=%x\n",i,m->handle,(uint64_t)m->va_address,(uint64_t)m->map_size,(uint64_t)m->offset_in_bo,m->flags);
            if(m->map_size<=16*1024*1024 && total+m->map_size<=64*1024*1024) {dump(fd,seq,i,m);total+=m->map_size;}
        }
    }
    const char *block_mode=getenv("SGPU_CAPTURE_BLOCK_CS");
    bool block_cs=req==DRM_IOCTL_AMDGPU_CS && block_mode && !strcmp(block_mode,"1");
    const char *block_ip=getenv("SGPU_CAPTURE_BLOCK_IP");
    if(block_cs && block_ip && !strcmp(block_ip,"compute")) {
        union drm_amdgpu_cs *cs=arg;
        bool known=false, compute=false;
        if(cs->in.num_chunks<=64) for(unsigned i=0;i<cs->in.num_chunks;i++) {
            struct drm_amdgpu_cs_chunk *c=(void*)(uintptr_t)((uint64_t*)(uintptr_t)cs->in.chunks)[i];
            if(c->chunk_id==AMDGPU_CHUNK_ID_IB && c->length_dw>=8) {
                struct drm_amdgpu_cs_chunk_ib *ib=(void*)(uintptr_t)c->chunk_data;
                known=true;
                compute|=ib->ip_type==AMDGPU_HW_IP_COMPUTE;
            }
        }
        block_cs=!known || compute;
    }
    if(block_cs) {
        blocked_submits++;
        fprintf(stderr,"capture_blocked_cs=%u kernel_cs_ioctl=0 errno=%d\n",blocked_submits,ECANCELED);
        pthread_mutex_unlock(&lock);
        errno=ECANCELED;
        return -1;
    }
    errno=0;int raw=(int)syscall(SYS_ioctl,fd,req,arg),error=errno;
    fprintf(stderr,"drm_ioctl fd=%d request=%lx raw=%d errno=%d cs=%u\n",fd,req,raw,error,seq);
    if(req==DRM_IOCTL_AMDGPU_CS && !raw) fprintf(stderr,"capture_seqno=%" PRIu64 "\n",(uint64_t)((union drm_amdgpu_cs*)arg)->out.handle);
    if(req==DRM_IOCTL_AMDGPU_CTX && !raw) {
        uint32_t *p=arg;fprintf(stderr,"ctx_out=%08x,%08x,%08x,%08x\n",p[0],p[1],p[2],p[3]);
    }
    if(is_va && !raw) {
        fprintf(stderr,"va_operation=%u handle=%u va=%" PRIx64 " size=%" PRIu64 " flags=%x\n",va.operation,va.handle,(uint64_t)va.va_address,(uint64_t)va.map_size,va.flags);
        if(va.operation==AMDGPU_VA_OP_MAP && used<4096) maps[used++]=(struct mapping){fd,va};
        else if(va.operation==AMDGPU_VA_OP_UNMAP) for(unsigned i=0;i<used;i++) if(maps[i].fd==fd && maps[i].va.va_address==va.va_address) maps[i].va.handle=0;
    }
    pthread_mutex_unlock(&lock);errno=error;return raw;
}
