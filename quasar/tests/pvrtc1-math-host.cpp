#include <cstdint>
#include <cstdio>
#include <vector>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <string>
#include "../third_party/powervr-pvrtc/PVRTDecompress.h"
using uint=uint32_t;
using std::min;
struct ivec4 {
   int x,y,z,w;
   ivec4(int a,int b,int c,int d):x(a),y(b),z(c),w(d){}
   ivec4 operator*(int n)const{return {x*n,y*n,z*n,w*n};}
   ivec4 operator+(ivec4 a)const{return {x+a.x,y+a.y,z+a.z,w+a.w};}
   ivec4 operator/(int n)const{return {x/n,y/n,z/n,w/n};}
};
struct uvec2 {uint x,y;};
static std::vector<uvec2> input;
static uvec2 pvrtc_word_at(int x,int y,int nx,int ny);
#include "pvrtc1_decode.glslinc"
static uvec2 pvrtc_word_at(int x,int y,int nx,int ny){return input.at(pvrtc_morton(x,y,nx,ny));}
static void export_fixtures(const char *prefix){
   uint rng=0x678321;
   for(unsigned id=0;id<4;++id){
      uint header[]={0x36545650u,id<2?2u:4u,id%2,64,32,7,2};
      std::ofstream file(std::string(prefix)+"-"+std::to_string(id)+".bin",std::ios::binary);
      if(!file)std::exit(2);
      file.write(reinterpret_cast<const char*>(header),sizeof(header));
      for(unsigned layer=0;layer<header[6];++layer)for(unsigned mip=0;mip<header[5];++mip){
         unsigned w=std::max(1u,header[3]>>mip),h=std::max(1u,header[4]>>mip),ww=header[1]==2?8:4;
         input.resize(std::max(2u,(w+ww-1)/ww)*std::max(2u,(h+3)/4));
         for(auto &word:input){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;word.x=rng;
            rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;word.y=rng;}
         std::vector<uint8_t> ref(w*h*4);
         pvr::PVRTDecompressPVRTC(input.data(),header[1]==2,w,h,ref.data());
         uint sizes[]={uint(input.size()*8),uint(ref.size())};
         file.write(reinterpret_cast<const char*>(sizes),sizeof(sizes));
         file.write(reinterpret_cast<const char*>(input.data()),sizes[0]);
         file.write(reinterpret_cast<const char*>(ref.data()),sizes[1]);
      }
      if(!file)std::exit(2);
   }
}
int main(int argc,char **argv){
   unsigned cases=0,pixels=0,wrong=0;uint rng=0x12487;
   for(int bpp:{2,4})for(int w:{1,2,4,8,16,32,64,128})for(int h:{1,4,8,16,32})for(int variant=0;variant<6;++variant){
      int nx=std::max(2,(w+(bpp==2?7:3))/(bpp==2?8:4)),ny=std::max(2,(h+3)/4);
      input.resize(nx*ny);
      for(auto &word:input){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;word.x=rng;
         rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;word.y=rng;
         if(variant==0)word.y=0xfc00fc00u;
         if(variant==1)word.y=0x83e083e0u;
         if(variant==2)word.y=0x801f801eu;
         if(variant==3)word.y=0;
         if(variant==4){word.y|=1;word.x&=~1u;}
      }
      std::vector<uint8_t> ref(w*h*4);
      pvr::PVRTDecompressPVRTC(input.data(),bpp==2,w,h,ref.data());
      for(int y=0;y<h;++y)for(int x=0;x<w;++x){
         ivec4 c=pvrtc_decode_pixel(x,y,nx,ny,bpp);int got[]={c.x,c.y,c.z,c.w};
         for(int channel=0;channel<4;++channel)if((uint8_t)got[channel]!=ref[(y*w+x)*4+channel]){
            if(wrong<5)std::printf("mismatch bpp=%d w=%d h=%d variant=%d x=%d y=%d c=%d got=%d ref=%u\n",bpp,w,h,variant,x,y,channel,got[channel],ref[(y*w+x)*4+channel]);
            ++wrong;
         }
         ++pixels;
      }
      ++cases;
   }
   std::printf("pvrtc1_math=%s cases=%u pixels=%u mismatched_channels=%u gpu_tested=0\n",wrong?"FAIL":"PASS",cases,pixels,wrong);
   if(!wrong&&argc==2)export_fixtures(argv[1]);
   return wrong?1:0;
}
