/* SPDX-License-Identifier: MIT */
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#include "quasar_astc_hdr.h"
#include "quasar_bc_decode.h"
#include "util/half_float.h"
static uint16_t native_half(float value) {
   _Float16 h=(_Float16)value;uint16_t bits;std::memcpy(&bits,&h,2);return bits;
}
static float native_float(uint16_t bits) {
   _Float16 h;std::memcpy(&h,&bits,2);return float(h);
}
#define _mesa_half_to_float native_float
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wsign-compare"
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#include "util/format/texcompress_bptc_tmp.h"
#pragma clang diagnostic pop
#undef _mesa_half_to_float
static uint rng=0x9406a57cu;
static uint random_word() {rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void require(bool ok,const char *what) {if(!ok){std::printf("FAIL %s\n",what);std::exit(1);}}
using HalfBlock=std::array<uint,48>;
using Record=std::array<uint,8>;
static HalfBlock decode(const uint words[4],bool sign) {
   HalfBlock rgb{};auto state=quasar_bc6_prepare(words,sign);
   for(int p=0;p<16;p++) {
      int local[3];quasar_bc6_state_pixel(state,words,sign,p,local);
      float independent[4];fetch_rgb_float_from_block(reinterpret_cast<const uint8_t *>(words),independent,p,sign);
      for(unsigned c=0;c<3;c++) {
         rgb[3*p+c]=uint(local[c]);
         require(rgb[3*p+c]==native_half(independent[c]),"BC6H decoder differs from Mesa CPU oracle");
      }
   }
   return rgb;
}
static uint field(const AstcBlock &block,uint bit,uint count) {
   uint value=block.word[bit/32]>>(bit%32);
   if(bit%32+count>32)value|=block.word[bit/32+1]<<(32-bit%32);
   return value&((1u<<count)-1u);
}
static std::array<uint16_t,64> model(const AstcBlock &block) {
   std::array<uint16_t,64> rgba{};
   for(uint p=0;p<16;p++) {
      rgba[4*p+3]=0x3c00;
      if(block.word[0]==0xfffffffcu&&block.word[1]==0xffffffffu) {
         for(uint c=0;c<3;c++) rgba[4*p+c]=uint16_t(field(block,64+16*c,16));
      } else {
         uint rank=bitfieldReverse(field(block,128-3*(p+1),3))>>29;
         uint w=rank*9+(rank>=4?1:0);
         for(uint c=0;c<3;c++) {
            uint shift=c==2?9:8,mask=c==2?127:255;
            uint a=(field(block,17+16*c,8)&mask)<<shift;
            uint b=(field(block,25+16*c,8)&mask)<<shift;
            rgba[4*p+c]=uint16_t(quasar_astc_hdr_to_half((a*(64-w)+b*w+32)>>6));
         }
      }
   }
   return rgba;
}
static void write_file(const std::string &path,const void *data,size_t bytes) {
   std::ofstream f(path,std::ios::binary);f.write(reinterpret_cast<const char *>(data),bytes);require(bool(f),"write failed");
}
int main(int argc,char **argv) {
   if(argc!=2)return 2;
   for(uint h=0;h<0x7c00;h++) require(quasar_astc_hdr_to_half(quasar_astc_hdr_from_half(h))==h,"half/log round trip");
   unsigned rejected=0;
   for(uint h=0x7c00;h<65536;h++) {
      HalfBlock rgb{};rgb[0]=h;AstcBlock block;
      require(!quasar_astc_hdr4x4(rgb.data(),4,4,block),"negative/nonfinite input accepted");rejected++;
   }
   std::vector<AstcBlock> blocks;
   std::vector<std::array<uint16_t,64>> source,predicted;
   std::vector<Record> gpu_input,gpu_expected;
   auto append=[&](const HalfBlock &rgb,uint width=4,uint height=4) {
      AstcBlock block;require(quasar_astc_hdr4x4(rgb.data(),width,height,block),"positive finite input rejected");
      blocks.push_back(block);predicted.push_back(model(block));
      std::array<uint16_t,64> ref{};
      for(uint p=0;p<16;p++) {
         uint x=p%4<width?p%4:width-1,y=p/4<height?p/4:height-1;
         for(uint c=0;c<3;c++) ref[4*p+c]=uint16_t(rgb[3*(4*y+x)+c]);ref[4*p+3]=0x3c00;
      }
      source.push_back(ref);
   };
   std::printf("GROUP constant first=0 blocks=%u\n",0x7c00);
   for(uint h=0;h<0x7c00;h++) {
      HalfBlock rgb{};
      for(uint p=0;p<16;p++) {rgb[3*p]=h;rgb[3*p+1]=(h*37)%0x7c00;rgb[3*p+2]=(h*97)%0x7c00;}
      append(rgb);require(predicted.back()==source.back(),"constant HDR half values changed");
   }
   const uint modes[]={0,1,2,6,10,14,18,22,26,30,3,7,11,15};
   const char *names[]={"gradient","narrow","noise","bc6h-modes","partial"};
   for(uint group=0;group<5;group++) {
      std::printf("GROUP %s first=%zu blocks=512\n",names[group],blocks.size());
      for(uint i=0;i<512;i++) {
         HalfBlock rgb{};uint width=4,height=4;
         if(group==3) {
            uint words[4];for(auto &word:words)word=random_word();
            uint mode=modes[i%14],mask=mode<2?3:31;words[0]=(words[0]&~mask)|mode;
            rgb=decode(words,false);
         } else {
            for(uint p=0;p<16;p++) for(uint c=0;c<3;c++) {
               float base=std::ldexp(1.0f,int(i%28)-12),v=base*(1.0f+float(p)/5.0f)/float(1u<<c);
               if(group==1)v=base*(1.0f+float((p*7+c*3)%16)/256.0f);
               rgb[3*p+c]=group==2?random_word()%0x7c00:native_half(std::fmin(v,65504.0f));
            }
            if(group==4) {
               width=1+i%4;height=1+(i/4)%4;
               for(uint p=0;p<16;p++) if(p%4>=width||p/4>=height)
                  for(uint c=0;c<3;c++)rgb[3*p+c]=0xffff;
            }
         }
         append(rgb,width,height);
      }
   }
   unsigned signed_accepted=0,signed_rejected=0;
   for(uint sign=0;sign<2;sign++) for(uint i=0;i<14*128;i++) {
      Record input{},output{};for(uint c=0;c<4;c++)input[c]=random_word();
      uint mode=modes[i%14],mask=mode<2?3:31;input[0]=(input[0]&~mask)|mode;
      input[4]=1+i%4;input[5]=1+(i/4)%4;input[6]=sign;
      HalfBlock rgb=decode(input.data(),sign!=0);AstcBlock block;
      bool accepted=quasar_astc_hdr4x4(rgb.data(),input[4],input[5],block);
      require(sign||accepted,"unsigned BC6H input rejected");
      std::memcpy(output.data(),block.word,16);output[4]=accepted?1:0;
      if(sign){signed_accepted+=accepted;signed_rejected+=!accepted;}
      gpu_input.push_back(input);gpu_expected.push_back(output);
   }
   unsigned columns=16,width=columns*4,height=unsigned(blocks.size()/columns)*4;
   gpu_input.push_back(gpu_input.front());gpu_expected.push_back(gpu_expected.front());
   std::vector<uint16_t> src_image(width*height*4),model_image(src_image.size());
   for(uint b=0;b<blocks.size();b++) for(uint p=0;p<16;p++) for(uint c=0;c<4;c++) {
      unsigned offset=(((b/columns)*4+p/4)*width+(b%columns)*4+p%4)*4+c;
      src_image[offset]=source[b][4*p+c];model_image[offset]=predicted[b][4*p+c];
   }
   unsigned char header[16]={0x13,0xab,0xa1,0x5c,4,4,1,0,0,0,0,0,0,1,0,0};
   for(uint i=0;i<3;i++){header[7+i]=width>>(8*i);header[10+i]=height>>(8*i);}
   const std::string out=argv[1];
   std::ofstream astc(out+"/corpus.astc",std::ios::binary);astc.write(reinterpret_cast<char *>(header),16);
   astc.write(reinterpret_cast<char *>(blocks.data()),blocks.size()*16);require(bool(astc),"ASTC write failed");
   write_file(out+"/source.rgba16",src_image.data(),src_image.size()*2);
   write_file(out+"/model.rgba16",model_image.data(),model_image.size()*2);
   write_file(out+"/gpu-input.bin",gpu_input.data(),gpu_input.size()*32);
   write_file(out+"/gpu-expected.bin",gpu_expected.data(),gpu_expected.size()*32);
   std::printf("PASS hdr_host blocks=%zu constants=%u rejected_nonfinite_signed=%u gpu_cases=%zu signed_accepted=%u signed_rejected=%u size=%ux%u gpu_tested=0\n",
      blocks.size(),0x7c00,rejected,gpu_input.size(),signed_accepted,signed_rejected,width,height);
   return 0;
}
