/* SPDX-License-Identifier: MIT. Exact runtime capability query with controlled allocator responses. */
#undef NDEBUG
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#define ANDROID_API_LEVEL 34
#define AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM 1
#define AHARDWAREBUFFER_USAGE_GPU_FRAMEBUFFER (1ull<<9)
#define AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE (1ull<<8)
#define AHARDWAREBUFFER_USAGE_COMPOSER_OVERLAY (1ull<<11)
#define AHARDWAREBUFFER_USAGE_FRONT_BUFFER (1ull<<32)
typedef struct { uint32_t width,height,layers,format;uint64_t usage;uint32_t stride,rfu0;uint64_t rfu1; } AHardwareBuffer_Desc;
struct u_gralloc { int unused; };
static struct u_gralloc allocator;
static int have_gralloc,gralloc_result,ahb_result,ng,na;
static uint64_t gralloc_usage;
static struct u_gralloc *vk_android_get_ugralloc(void){return have_gralloc?&allocator:NULL;}
static int u_gralloc_get_front_rendering_usage(struct u_gralloc *g,uint64_t *usage)
{assert(g==&allocator);++ng;*usage=gralloc_usage;return gralloc_result;}
static int AHardwareBuffer_isSupported(const AHardwareBuffer_Desc *d)
{
   ++na;assert(d->width==64&&d->height==64&&d->layers==1&&d->format==1);
   assert(d->usage==(AHARDWAREBUFFER_USAGE_GPU_FRAMEBUFFER|AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE|
      AHARDWAREBUFFER_USAGE_COMPOSER_OVERLAY|AHARDWAREBUFFER_USAGE_FRONT_BUFFER));return ahb_result;
}
#include "tested_front_buffer.inc"
static unsigned checked;
static void test(const char *name,int gralloc,int gr,int ar,uint64_t gu,uint64_t expected,int expect_ahb)
{
   have_gralloc=gralloc;gralloc_result=gr;ahb_result=ar;gralloc_usage=gu;ng=na=0;
   uint64_t result=vk_android_get_front_buffer_usage();
   assert(result==expected&&ng==gralloc&&na==expect_ahb);++checked;printf("front_buffer_case=%s PASS\n",name);
}
int main(void)
{
   test("standard_supported",0,0,1,0,AHARDWAREBUFFER_USAGE_FRONT_BUFFER,1);
   test("standard_unsupported",0,0,0,0,0,1);
   test("allocator_error",0,0,-1,0,0,1);
   test("private_supported",1,0,0,0x10000000,0x10000000,0);
   test("private_zero_standard_supported",1,0,1,0,AHARDWAREBUFFER_USAGE_FRONT_BUFFER,1);
   test("private_unavailable_standard_supported",1,-1,1,0,AHARDWAREBUFFER_USAGE_FRONT_BUFFER,1);
   test("both_unavailable",1,-1,0,0,0,1);
   test("zero_private_allocator_error",1,0,-1,0,0,1);
   printf("front_buffer_usage_host=PASS checked=%u\n",checked);return 0;
}
