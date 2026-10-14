#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#undef NDEBUG
#include <assert.h>
#include "vulkan/vulkan_core.h"
#define MAX2(a,b) ((a)>(b)?(a):(b))
#define DIV_ROUND_UP(n,d) (((n)+(d)-1)/(d))
struct vk_image { VkExtent3D extent; unsigned array_layers,format; };
struct radv_image {struct vk_image vk;struct {uint64_t addr;void *bo;} bindings[1];uint64_t pvrtc_mip_offsets[32],pvrtc_layer_stride;};
struct radv_cmd_buffer {int vk;};
static unsigned decoded;
static unsigned u_minify(unsigned n,unsigned level){return MAX2(n>>level,1);}
static unsigned vk_format_get_blockwidth(unsigned n){return n;}
static unsigned vk_image_subresource_layer_count(const struct vk_image *i,const VkImageSubresourceLayers *r){return r->layerCount==VK_REMAINING_ARRAY_LAYERS?i->array_layers-r->baseArrayLayer:r->layerCount;}
static VkAddressCopyFlagsKHR radv_get_copy_flags_from_bo(void *p){(void)p;return 0;}
static void vk_command_buffer_set_error(int *p,VkResult result){*p=result;}
static uintptr_t base_a,base_b;static size_t size_a,size_b;
static bool in_range(uint64_t address,uint64_t bytes,uintptr_t base,size_t n){return address>=base&&bytes<=n&&address-base<=n-bytes;}
static void radv_copy_memory(struct radv_cmd_buffer *cb,uint64_t src,uint64_t dst,uint64_t size,VkAddressCopyFlagsKHR a,VkAddressCopyFlagsKHR b){
   (void)cb;(void)a;(void)b;
   assert(in_range(src,size,base_a,size_a)||in_range(src,size,base_b,size_b));
   assert(in_range(dst,size,base_a,size_a)||in_range(dst,size,base_b,size_b));
   memcpy((void*)(uintptr_t)dst,(void*)(uintptr_t)src,(size_t)size);
}
static void radv_meta_decode_pvrtc1(struct radv_cmd_buffer *c,struct radv_image *i,const VkImageSubresourceLayers *s){(void)c;(void)i;(void)s;++decoded;}
#include "tested_pvrtc_copy.inc"

int main(void){
   unsigned cases=0;
   for(unsigned ww=4;ww<=8;ww+=4)for(unsigned w=1;w<=64;w*=2)for(unsigned h=1;h<=32;h*=2)for(unsigned layered=0;layered<2;++layered){
      unsigned nx=MAX2(DIV_ROUND_UP(w,ww),2),ny=MAX2(DIV_ROUND_UP(h,4),2),layers=layered?3:1;
      const unsigned pitch=nx+3,height=ny+2;
      size_a=(size_t)pitch*height*layers*8+96;size_b=(size_t)nx*ny*(layers+2)*8+256;
      uint8_t *memory=malloc(size_a),*shadow=malloc(size_b),*expected=malloc(size_b);
      assert(memory&&shadow&&expected);base_a=(uintptr_t)memory;base_b=(uintptr_t)shadow;
      memset(memory,0xd3,size_a);memset(shadow,0xa5,size_b);memset(expected,0xa5,size_b);
      struct radv_image image={.vk={{w,h,1},layers+2,ww},.bindings={{base_b,NULL}},.pvrtc_layer_stride=(uint64_t)nx*ny*8};
      image.pvrtc_mip_offsets[0]=128;
      for(unsigned l=0;l<layers;++l)for(unsigned y=0;y<ny;++y)for(unsigned x=0;x<nx*8;++x){
         uint8_t v=(uint8_t)(l*79+y*13+x*7);
         memory[48+((size_t)l*height+y)*pitch*8+x]=v;
         expected[128+(l+1)*image.pvrtc_layer_stride+(size_t)y*nx*8+x]=v;
      }
      const VkDeviceMemoryImageCopyKHR region={.addressRange={base_a+48,size_a-96},
         .addressRowLength=pitch*ww,.addressImageHeight=height*4,
         .imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,1,layers},.imageExtent={w,h,1}};
      struct radv_cmd_buffer cb={0};decoded=0;
      radv_meta_copy_pvrtc1_memory(&cb,&image,&region,0,true);
      assert(cb.vk==0&&decoded==1&&!memcmp(shadow,expected,size_b));
      memset(memory,0xd3,size_a);
      radv_meta_copy_pvrtc1_memory(&cb,&image,&region,0,false);
      assert(cb.vk==0&&decoded==1);
      for(unsigned l=0;l<layers;++l)for(unsigned y=0;y<height;++y)for(unsigned x=0;x<pitch*8;++x){
         uint8_t want=y<ny&&x<nx*8?(uint8_t)(l*79+y*13+x*7):0xd3;
         assert(memory[48+((size_t)l*height+y)*pitch*8+x]==want);
      }
      for(unsigned j=0;j<48;++j)assert(memory[j]==0xd3&&memory[size_a-48+j]==0xd3);
      VkDeviceMemoryImageCopyKHR truncated=region;truncated.addressRange.size=(layers-1)*(uint64_t)pitch*height*8+(ny-1)*(uint64_t)pitch*8+nx*8-1;
      cb.vk=0;decoded=0;radv_meta_copy_pvrtc1_memory(&cb,&image,&truncated,0,true);
      assert(cb.vk==VK_ERROR_FORMAT_NOT_SUPPORTED&&decoded==0);
      free(memory);free(shadow);free(expected);++cases;
   }
   printf("pvrtc1_copy=PASS cases=%u gpu_tested=0\n",cases);return 0;
}
