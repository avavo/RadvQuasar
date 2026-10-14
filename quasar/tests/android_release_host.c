/* SPDX-License-Identifier: MIT. Exact Android release function; verify queue order and error propagation. */
#undef NDEBUG
#define VK_NO_PROTOTYPES
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <vulkan/vulkan.h>
struct vk_device {
   void *copy_sync_payloads;
   struct { PFN_vkQueueSubmit2 QueueSubmit2; PFN_vkGetSemaphoreFdKHR GetSemaphoreFdKHR; } dispatch_table;
};
struct vk_queue { struct { struct vk_device *device; } base; VkSemaphore anb_semaphore; };
#define VK_FROM_HANDLE(type,name,handle) struct type *name=(void *)(uintptr_t)(handle)
#define STACK_ARRAY(type,name,count) type name[(count)?(count):1]
#define STACK_ARRAY_FINISH(name) (void)(name)
static VkDevice vk_device_to_handle(struct vk_device *device) { return (VkDevice)device; }
static int init_result,copy_result,submit_result,export_result,ni,nc,ns,ne;
static unsigned expected_waits;
static VkSemaphore expected_sema;
static VkResult vk_anb_semaphore_init_once(struct vk_queue *q,struct vk_device *d)
{assert(q->base.device==d);++ni;if(!init_result)q->anb_semaphore=expected_sema;return init_result;}
static void validate_infos(uint32_t waits,const VkSemaphoreSubmitInfo *wi,uint32_t signals,const VkSemaphoreSubmitInfo *si)
{
   assert(waits==expected_waits&&signals==1&&si->semaphore==expected_sema&&si->stageMask==VK_PIPELINE_STAGE_2_TRANSFER_BIT);
   for(unsigned i=0;i<waits;++i)assert(wi[i].semaphore==(VkSemaphore)(uintptr_t)(41+i)&&wi[i].stageMask==VK_PIPELINE_STAGE_2_TRANSFER_BIT);
}
static VkResult vk_device_copy_semaphore_payloads(struct vk_device *d,uint32_t waits,const VkSemaphoreSubmitInfo *wi,
   uint32_t signals,const VkSemaphoreSubmitInfo *si,uint32_t fences,const void *fi)
{assert(d->copy_sync_payloads&&waits>0&&fences==0&&!fi);++nc;validate_infos(waits,wi,signals,si);return copy_result;}
static VkResult VKAPI_CALL submit_mock(VkQueue q,uint32_t count,const VkSubmitInfo2 *info,VkFence fence)
{
   (void)q;assert(count==1&&fence==VK_NULL_HANDLE&&info->sType==VK_STRUCTURE_TYPE_SUBMIT_INFO_2&&info->commandBufferInfoCount==0);
   ++ns;validate_infos(info->waitSemaphoreInfoCount,info->pWaitSemaphoreInfos,info->signalSemaphoreInfoCount,info->pSignalSemaphoreInfos);
   return submit_result;
}
static VkResult VKAPI_CALL export_mock(VkDevice d,const VkSemaphoreGetFdInfoKHR *info,int *fd)
{
   (void)d;assert(info->semaphore==expected_sema&&info->handleType==VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT);
   ++ne;if(!export_result)*fd=77;return export_result;
}
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-parameter"
#include "tested_release.inc"
#pragma clang diagnostic pop
static unsigned checked;
static void test(const char *name,unsigned waits,int copy,int init_err,int queue_err,int fd_err,int expect_copy,int expect_submit,int expect_export,int expect_result)
{
   init_result=init_err;copy_result=submit_result=queue_err;export_result=fd_err;ni=nc=ns=ne=0;
   expected_waits=waits;expected_sema=(VkSemaphore)(uintptr_t)17;
   struct vk_device d={.copy_sync_payloads=copy?(void*)1:NULL,.dispatch_table={submit_mock,export_mock}};
   struct vk_queue q={.base={&d}};VkSemaphore sems[]={(VkSemaphore)(uintptr_t)41,(VkSemaphore)(uintptr_t)42};int fd=-999;
   int r=vk_common_QueueSignalReleaseImageANDROID((VkQueue)&q,waits,sems,(VkImage)(uintptr_t)57,&fd);
   assert(r==expect_result&&ni==1&&nc==expect_copy&&ns==expect_submit&&ne==expect_export);
   assert(fd==(!fd_err&&expect_export?77:-999));++checked;printf("release_case=%s PASS\n",name);
}
int main(void)
{
   test("zero_waits_copy_provider",0,1,0,0,0,0,1,1,VK_SUCCESS);
   test("zero_waits_no_copy_provider",0,0,0,0,0,0,1,1,VK_SUCCESS);
   test("one_wait_copy",1,1,0,0,0,1,0,1,VK_SUCCESS);
   test("two_waits_submit",2,0,0,0,0,0,1,1,VK_SUCCESS);
   test("init_error",1,1,VK_ERROR_OUT_OF_HOST_MEMORY,0,0,0,0,0,VK_ERROR_OUT_OF_HOST_MEMORY);
   test("copy_error",1,1,0,VK_ERROR_DEVICE_LOST,0,1,0,0,VK_ERROR_DEVICE_LOST);
   test("zero_submit_error",0,1,0,VK_ERROR_DEVICE_LOST,0,0,1,0,VK_ERROR_DEVICE_LOST);
   test("export_error",1,1,0,0,VK_ERROR_INVALID_EXTERNAL_HANDLE,1,0,1,VK_ERROR_INVALID_EXTERNAL_HANDLE);
   printf("android_release_host=PASS checked=%u\n",checked);return 0;
}
