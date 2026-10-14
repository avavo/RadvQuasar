/* SPDX-License-Identifier: MIT. Compile the exact driver export function against mock DRM callbacks. */
#undef NDEBUG
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#ifndef ETIME
#define ETIME 62
#endif
#ifndef EOPNOTSUPP
#define EOPNOTSUPP 95
#endif
#define DRM_SYNCOBJ_WAIT_FLAGS_WAIT_FOR_SUBMIT (1u << 1)
#define DRM_SYNCOBJ_WAIT_FLAGS_WAIT_AVAILABLE (1u << 2)
typedef int VkResult;
#define VK_SUCCESS 0
#define VK_ERROR_UNKNOWN -13
struct util_sync_provider;
struct util_sync_provider {
   int (*wait)(struct util_sync_provider *, uint32_t *, unsigned, int64_t, unsigned, uint32_t *);
   int (*timeline_wait)(struct util_sync_provider *, uint32_t *, uint64_t *, unsigned, int64_t, unsigned, uint32_t *);
   int (*export_sync_file)(struct util_sync_provider *, uint32_t, int *);
};
struct vk_device { struct util_sync_provider *sync; };
struct vk_sync { uint32_t unused; };
struct vk_drm_syncobj { struct vk_sync base; uint32_t syncobj; };
static struct vk_drm_syncobj *to_drm_syncobj(struct vk_sync *s) { return (void *)s; }
static uint64_t os_time_get_absolute_timeout(uint64_t ns) { assert(ns==5000000000ull);return 42000000000ull; }
static VkResult vk_errorf(struct vk_device *d, VkResult r, const char *fmt, ...) { (void)d;(void)fmt;return r; }
static int timeline_result,timeline_errno,legacy_result,export_result,nt,nw,ne;
static int wait_legacy(struct util_sync_provider *p,uint32_t *hs,unsigned n,int64_t timeout,unsigned flags,uint32_t *first)
{
   (void)p;assert(*hs==17&&n==1&&timeout==42000000000ll&&flags==DRM_SYNCOBJ_WAIT_FLAGS_WAIT_FOR_SUBMIT&&!first);
   ++nw;return legacy_result;
}
static int wait_available(struct util_sync_provider *p,uint32_t *hs,uint64_t *points,unsigned n,int64_t timeout,unsigned flags,uint32_t *first)
{
   (void)p;assert(*hs==17&&*points==0&&n==1&&timeout==42000000000ll&&
      flags==(DRM_SYNCOBJ_WAIT_FLAGS_WAIT_FOR_SUBMIT|DRM_SYNCOBJ_WAIT_FLAGS_WAIT_AVAILABLE)&&!first);
   assert(errno==0);++nt;errno=timeline_errno;return timeline_result;
}
static int do_export(struct util_sync_provider *p,uint32_t handle,int *fd)
{ (void)p;assert(handle==17);++ne;if(!export_result)*fd=23;return export_result; }
#include "tested_guard.inc"

static unsigned checked;
static void check_case(const char *name,int tr,int te,int lr,int er,int timeline,int expect_legacy,int expect_export,int expect_result)
{
   timeline_result=tr;timeline_errno=te;legacy_result=lr;export_result=er;nt=nw=ne=0;
   struct util_sync_provider p={wait_legacy,timeline?wait_available:NULL,do_export};
   struct vk_device d={&p};struct vk_drm_syncobj sync={{0},17};int fd=-777;
   errno=EINVAL;
   int result=vk_drm_syncobj_export_sync_file(&d,&sync.base,&fd);
   assert(result==expect_result&&nw==expect_legacy&&ne==expect_export&&nt==timeline);
   assert(fd==(!er&&expect_export?23:-777));
   ++checked;printf("guard_case=%s PASS\n",name);
}
int main(void)
{
   check_case("materialized_in_flight",0,0,-ETIME,0,1,0,1,VK_SUCCESS);
   check_case("unsupported_einval",-EINVAL,0,0,0,1,1,1,VK_SUCCESS);
   check_case("unsupported_eopnotsupp",-EOPNOTSUPP,0,0,0,1,1,1,VK_SUCCESS);
   check_case("posix_einval",-1,EINVAL,0,0,1,1,1,VK_SUCCESS);
   check_case("posix_eopnotsupp",-1,EOPNOTSUPP,0,0,1,1,1,VK_SUCCESS);
   check_case("unsupported_fallback_timeout",-EINVAL,0,-ETIME,0,1,1,0,VK_ERROR_UNKNOWN);
   check_case("available_timeout",-ETIME,0,0,0,1,0,0,VK_ERROR_UNKNOWN);
   check_case("available_io_error",-EIO,0,0,0,1,0,0,VK_ERROR_UNKNOWN);
   check_case("posix_timeout",-1,ETIME,0,0,1,0,0,VK_ERROR_UNKNOWN);
   check_case("negative_error_with_unrelated_errno",-EIO,EINVAL,0,0,1,0,0,VK_ERROR_UNKNOWN);
   check_case("missing_timeline_success",0,0,0,0,0,1,1,VK_SUCCESS);
   check_case("missing_timeline_timeout",0,0,-ETIME,0,0,1,0,VK_ERROR_UNKNOWN);
   check_case("export_error",0,0,0,-EIO,1,0,1,VK_ERROR_UNKNOWN);
   printf("sync_file_export_guard=PASS checked=%u\n",checked);return 0;
}
