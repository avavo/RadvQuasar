/* SPDX-License-Identifier: MIT */
#include "quasar_android_layout.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL line=%d expression=%s\n",__LINE__,#x);abort(); } } while (0)
static unsigned cases;

static void test_yuv_handles(void);

static void set64(int32_t *words, unsigned index, uint64_t value)
{
   words[index]=(uint32_t)value;words[index+1]=(uint32_t)(value>>32);
}

static void rgba(int32_t words[128],unsigned width,unsigned height,unsigned row)
{
   memset(words,0,128*sizeof(*words));words[0]=9;words[5]=0x59700795;
   words[30]=width;words[31]=height;words[35]=row/4;words[37]=1;words[39]=1;
   set64(words,41,(uint64_t)row*height);set64(words,45,row);
   set64(words,47,row/4);set64(words,49,height);
}

static int parse(const int32_t *words,size_t count,unsigned fds,uint64_t bytes,unsigned bpp,
                 struct quasar_android_layout *layout)
{
   struct quasar_android_layout before;
   memset(layout,0xa5,sizeof(*layout));before=*layout;
   int result=quasar_android_parse_samsung(words,count,fds,bytes,bpp,layout);
   if(result)CHECK(!memcmp(layout,&before,sizeof(before)));
   else {
      CHECK(layout->width&&layout->height&&layout->plane_count&&layout->plane_count<=2);
      for(unsigned p=0;p<layout->plane_count;p++){
         CHECK(layout->planes[p].stride>0&&layout->planes[p].stride<=INT32_MAX);
         CHECK(layout->planes[p].offset<=INT32_MAX);
         if(bytes)CHECK(layout->planes[p].offset<=bytes&&layout->planes[p].size<=bytes-layout->planes[p].offset);
      }
   }
   cases++;return result;
}

int main(void)
{
   test_yuv_handles();
   int32_t words[128];struct quasar_android_layout layout;
   for(unsigned width=1;width<=128;width++)for(unsigned height=1;height<=64;height+=5){
      unsigned row=((width+15)/16)*64;uint64_t bytes=(uint64_t)row*height;
      rgba(words,width,height,row);
      CHECK(!parse(words,61,1,bytes,4,&layout));CHECK(layout.planes[0].stride==row);
      CHECK(quasar_android_infer_stride(words,61,1,bytes,width,height,4)==row);
      CHECK(!quasar_android_resolve_linear(words,61,1,bytes,width,height,4,&layout));
      CHECK(layout.plane_count==1&&layout.planes[0].stride==row&&layout.planes[0].size==bytes);
      CHECK(parse(words,61,1,bytes-1,4,&layout)==(bytes>1?-EINVAL:0));
   }
   rgba(words,16,8,256);set64(words,45,0);
   CHECK(!parse(words,61,1,2048,4,&layout)&&layout.planes[0].stride==256);
   CHECK(!parse(words,61,1,2048,0,&layout)&&layout.planes[0].stride==256);
   set64(words,47,UINT64_MAX);set64(words,49,2);
   CHECK(parse(words,61,1,2048,0,&layout)==-EINVAL);
   rgba(words,16,8,256);set64(words,45,4);CHECK(parse(words,61,1,2048,4,&layout)==-EINVAL);
   rgba(words,16,8,256);set64(words,43,UINT64_MAX);CHECK(parse(words,61,1,2048,4,&layout)==-EINVAL);
   rgba(words,16,8,256);CHECK(!parse(words,61,1,0,4,&layout));
   words[38]=2;
   CHECK(quasar_android_infer_stride(words,61,1,2048,16,8,4)==0);
   CHECK(quasar_android_resolve_linear(words,61,1,2048,16,8,4,&layout)<0);
   memset(words,0,sizeof(words));words[11]=0x59700795;words[62]=2;
   words[1]=16;words[2]=8;words[3]=64;words[4]=8;words[5]=2048;
   CHECK(quasar_android_infer_stride(words,80,1,2048,16,8,4)==0);
   CHECK(quasar_android_resolve_linear(words,80,1,2048,16,8,4,&layout)<0);
   rgba(words,16,8,256);
   CHECK(!quasar_android_resolve_samsung_rgb_linear(words,61,1,2048,16,8,64,&layout));
   CHECK(layout.planes[0].stride == 256);
   struct quasar_android_layout before = layout;
   CHECK(quasar_android_resolve_samsung_rgb_linear(words,61,1,2048,16,8,63,&layout)<0);
   CHECK(!memcmp(&before,&layout,sizeof(layout)));
   CHECK(quasar_android_resolve_samsung_rgb_linear(words,61,2,2048,16,8,64,&layout)<0);
   CHECK(quasar_android_resolve_samsung_rgb_linear(words,61,1,2048,15,8,64,&layout)<0);
   words[38]=2;
   CHECK(quasar_android_resolve_samsung_rgb_linear(words,61,1,2048,16,8,64,&layout)<0);
   words[38]=0; words[37]=0x36;
   CHECK(quasar_android_resolve_samsung_rgb_linear(words,61,1,2048,16,8,64,&layout)<0);
   words[37]=1; words[5]=0;
   CHECK(quasar_android_resolve_samsung_rgb_linear(words,61,1,2048,16,8,64,&layout)<0);
   rgba(words,16,8,256);
   for(unsigned count=0;count<51;count++)CHECK(parse(words,count,1,2048,4,&layout)<0);
   CHECK(parse(words,61,0,2048,4,&layout)==-EINVAL);
   CHECK(parse(words,61,4,2048,4,&layout)==-EINVAL);
   words[5]=0;CHECK(parse(words,61,1,2048,4,&layout)==-ENOENT);
   CHECK(parse(NULL,0,0,0,0,&layout)==-ENOENT);

   rgba(words,16,8,64);words[37]=0x36;words[39]=2;
   set64(words,41,512);set64(words,45,64);set64(words,51,256);set64(words,53,512);set64(words,55,64);
   CHECK(!parse(words,61,1,768,0,&layout));CHECK(layout.plane_count==2&&layout.planes[1].offset==512);
   CHECK(parse(words,60,1,768,0,&layout)==-EINVAL);
   CHECK(parse(words,61,1,0,0,&layout)==-EINVAL);
   CHECK(parse(words,61,1,767,0,&layout)==-EINVAL);
   words[30]=15;CHECK(parse(words,61,1,768,0,&layout)==-EINVAL);words[30]=16;
   words[31]=7;CHECK(parse(words,61,1,768,0,&layout)==-EINVAL);words[31]=8;
   set64(words,53,511);CHECK(parse(words,61,1,768,0,&layout)==-EINVAL);set64(words,53,512);
   set64(words,55,63);CHECK(parse(words,61,1,768,0,&layout)==-EINVAL);set64(words,55,64);
   set64(words,51,255);CHECK(parse(words,61,1,768,0,&layout)==-EINVAL);

   memset(words,0,sizeof(words));words[0]=9;words[1]=16;words[2]=8;words[3]=64;words[4]=8;words[5]=2048;
   CHECK(quasar_android_infer_stride(words,6,1,2048,16,8,4)==256);
   words[5]=32;words[6]=16;words[7]=2048;
   CHECK(quasar_android_infer_stride(words,8,1,2048,16,8,4)==0);
   words[3]=INT32_MAX;words[4]=INT32_MAX;
   CHECK(quasar_android_infer_stride(words,6,1,UINT64_MAX,16,8,UINT32_MAX)==0);
   CHECK(quasar_android_infer_stride(words,6,9,2048,16,8,4)==0);
   CHECK(quasar_android_infer_stride(NULL,0,0,1,1,1,4)==0);

   uint32_t random=0x72938a21;
   for(unsigned iteration=0;iteration<10000;iteration++){
      for(unsigned i=0;i<128;i++){random^=random<<13;random^=random>>17;random^=random<<5;words[i]=random;}
      words[5]=0x59700795;
      CHECK(parse(words,61,1,UINT64_C(1)<<32,4,&layout)<0);
   }
   printf("PASS android_layout cases=%u malformed_handles=10000 ambiguous_stride=rejected output_on_error=preserved\n",cases);
   return 0;
}

static void test_yuv_handles(void)
{
   const unsigned schemas[][7] = {{5,30,37,38,39,40,41},{11,54,61,62,63,64,65}};
   const uint32_t formats[] = {0x105, 0x36, 0x32315659u};
   for (unsigned s = 0; s < 2; ++s) for (unsigned f = 0; f < 3; ++f) for (unsigned split = 0; split < 2; ++split) {
      int32_t words[128] = {0};
      unsigned planes = f == 2 ? 3 : 2, first = schemas[s][6];
      words[schemas[s][0]] = 0x59700795;
      words[schemas[s][1]] = 32; words[schemas[s][1]+1] = 16;
      words[schemas[s][2]] = formats[f]; words[schemas[s][3]] = 1;
      words[schemas[s][4]] = planes; words[schemas[s][5]] = split ? planes : 1;
      uint64_t sizes[3] = {0}, offset = 0;
      for (unsigned p = 0; p < planes; ++p) {
         uint64_t stride = f == 1 ? 64 : f == 2 && p ? 16 : 32;
         uint64_t size = stride * (p ? 8 : 16);
         unsigned fd = split ? p : 0, field = first + p * 10;
         set64(words, field, size); set64(words, field+2, split ? 0 : offset);
         set64(words, field+4, stride);
         sizes[fd] += size; offset += size;
      }
      struct quasar_android_layout layout, before;
      CHECK(!quasar_android_parse_samsung_yuv(words,128,split ? planes : 1,sizes,&layout));
      CHECK(layout.plane_count == planes && layout.planes[planes-1].fd_index == (split ? planes-1 : 0));
      before = layout;
      words[schemas[s][3]] = 2;
      CHECK(quasar_android_parse_samsung_yuv(words,128,split ? planes : 1,sizes,&layout) == -EINVAL);
      CHECK(!memcmp(&layout,&before,sizeof(layout)));
      words[schemas[s][3]] = 1;
      CHECK(quasar_android_parse_samsung_yuv(words,first+planes*10-1,split ? planes : 1,sizes,&layout) == -EINVAL);
      --sizes[split ? planes-1 : 0];
      CHECK(quasar_android_parse_samsung_yuv(words,128,split ? planes : 1,sizes,&layout) == -EINVAL);
   }
}
