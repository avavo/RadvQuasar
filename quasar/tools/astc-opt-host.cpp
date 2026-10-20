#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wsign-compare"
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#include "util/format/texcompress_bptc_tmp.h"
#pragma clang diagnostic pop

extern "C" void baseline_bc5(const uint32_t *,unsigned,unsigned,uint32_t *);
extern "C" void candidate_bc5(const uint32_t *,unsigned,unsigned,uint32_t *);
extern "C" void baseline_bc7(const uint32_t *,uint32_t *);
extern "C" void candidate_bc7(const uint32_t *,uint32_t *);
static uint32_t random_state=0x940a57cu;
static uint32_t next_random() {
   random_state^=random_state<<13;random_state^=random_state>>17;random_state^=random_state<<5;
   return random_state;
}
struct Block5 { uint32_t words[4]; unsigned width=4,height=4; };
using Block7=std::array<uint32_t,256>;
static void selector(Block5 &block,unsigned c,unsigned i,unsigned value) {
   unsigned bit=16+3*i;
   block.words[2*c+bit/32]|=value<<(bit%32);
   if (bit%32>29) block.words[2*c+bit/32+1]|=value>>(32-bit%32);
}
static Block5 block5(unsigned family,unsigned sequence) {
   Block5 block{};
   for (unsigned c=0;c<2;c++) {
      unsigned a=next_random()&255,b=next_random()&255;
      if (family==0 || (family==3&&c==0)) b=a;
      if (family==1) {a=next_random()%224;b=a+next_random()%33;if (sequence&1)std::swap(a,b);}
      if (family==2) {a=255;b=0;}
      block.words[2*c]=a|(b<<8);
      for (unsigned i=0;i<16;i++) {
         unsigned rank=next_random()&7;
         if (family==0 || (family==3&&c==0)) rank=0;
         if (family==1&&a<=b) rank%=6;
         if (family==2&&i<2) rank=i;
         selector(block,c,i,rank);
      }
   }
   return block;
}
static Block7 block7(unsigned family,unsigned sequence) {
   Block7 block{};
   unsigned first[4],second[4];
   for (unsigned c=0;c<4;c++) {first[c]=next_random()&255;second[c]=next_random()&255;}
   for (unsigned y=0;y<8;y++) for (unsigned x=0;x<8;x++) for (unsigned c=0;c<4;c++) {
      unsigned v=family==0?first[c]:family==1||family==2?(first[c]*(7-x)+second[c]*x+3)/7:next_random()&255;
      if (c==3) v=family==2?(y*255+3)/7:family==3?(sequence&1?next_random()&255:255):255;
      block[(y*8+x)*4+c]=v;
   }
   if (family==4) {
      uint32_t words[16];
      for (unsigned i=0;i<16;i++) words[i]=next_random();
      for (unsigned i=0;i<4;i++) {unsigned mode=(sequence+i)%8;words[4*i]=(words[4*i]&~((1u<<(mode+1))-1u))|(1u<<mode);}
      unsigned char decoded[256];
      decompress_rgba_unorm(8,8,reinterpret_cast<const uint8_t *>(words),32,decoded,32);
      for (unsigned i=0;i<256;i++) block[i]=decoded[i];
   }
   if (family>=5) {
      for (unsigned i=0;i<64;i++) for (unsigned c=0;c<4;c++) block[4*i+c]=first[c];
      if (family==6) block[4*(1+sequence%62)+sequence%4]^=1+sequence%255;
      if (family==7) for (unsigned i=0;i<64;i++) {
         unsigned delta=1+sequence%127;
         block[4*i]=128+((i+sequence)%3==0?delta:0);
         block[4*i+1]=128+((i+sequence)%3==1?delta:0);
         block[4*i+2]=128+((i+sequence)%3==2?delta:0);
         block[4*i+3]=sequence&1?255:((i&1)?0:255);
      }
      if (family==8) for (unsigned i=0;i<64;i++) block[4*i+3]=i%8<4?0:255;
   }
   return block;
}
static void check5(const Block5 &block,unsigned sequence) {
   uint32_t old[4],current[4];
   baseline_bc5(block.words,block.width,block.height,old);candidate_bc5(block.words,block.width,block.height,current);
   if (std::memcmp(old,current,16)) {
      std::printf("FAIL bc5 case=%u edge=%ux%u words=%08x/%08x/%08x/%08x old=%08x/%08x/%08x/%08x new=%08x/%08x/%08x/%08x\n",
         sequence,block.width,block.height,block.words[0],block.words[1],block.words[2],block.words[3],
         old[0],old[1],old[2],old[3],current[0],current[1],current[2],current[3]);std::exit(1);
   }
}
static void check7(const Block7 &block,unsigned sequence) {
   uint32_t old[4],current[4];baseline_bc7(block.data(),old);candidate_bc7(block.data(),current);
   if (std::memcmp(old,current,16)) {std::printf("FAIL bc7 case=%u\n",sequence);std::exit(1);}
}
static void write_astc(const std::string &path,unsigned footprint,unsigned columns,const std::vector<std::array<uint32_t,4>> &blocks) {
   unsigned width=columns*footprint,height=static_cast<unsigned>(blocks.size()/columns)*footprint;
   unsigned char header[16]={0x13,0xab,0xa1,0x5c,static_cast<unsigned char>(footprint),static_cast<unsigned char>(footprint),1,0,0,0,0,0,0,1,0,0};
   for (unsigned i=0;i<3;i++) {header[7+i]=width>>(8*i);header[10+i]=height>>(8*i);}
   std::ofstream file(path,std::ios::binary);file.write(reinterpret_cast<char *>(header),16);
   file.write(reinterpret_cast<const char *>(blocks.data()),blocks.size()*16);
   if (!file) std::exit(2);
}
template<typename Block,typename Function>
static double timed(const std::vector<Block> &blocks,Function function,unsigned repeats,uint64_t &checksum) {
   uint64_t sum=0;uint32_t output[4];
   auto start=std::chrono::steady_clock::now();
   for (unsigned r=0;r<repeats;r++) for (const auto &block:blocks) {
      function(block,output);sum+=uint64_t(output[0])+output[1]+output[2]+output[3];
   }
   double ns=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count();
   checksum=sum;return ns/(blocks.size()*repeats);
}
template<typename Block,typename Baseline,typename Candidate>
static void bench(const char *name,const std::vector<Block> &blocks,Baseline baseline,Candidate candidate) {
   uint64_t oldsum,newsum;
   double warm=timed(blocks,baseline,1,oldsum);timed(blocks,candidate,1,newsum);
   if (oldsum!=newsum)std::exit(1);
   unsigned repeats=std::max(1u,std::min(1000u,unsigned(60000000.0/(warm*blocks.size()))));
   for (unsigned round=0;round<7;round++) {
      double oldtime,newtime;
      if (round&1) {newtime=timed(blocks,candidate,repeats,newsum);oldtime=timed(blocks,baseline,repeats,oldsum);}
      else {oldtime=timed(blocks,baseline,repeats,oldsum);newtime=timed(blocks,candidate,repeats,newsum);}
      if (oldsum!=newsum)std::exit(1);
      std::printf("BENCH,%s,%u,%.6f,%.6f,%llu\n",name,round,oldtime,newtime,static_cast<unsigned long long>(oldsum));
      std::fflush(stdout);
   }
}
int main(int argc,char **argv) {
   if (argc<2||argc>3)return 2;
   if (argc==3) {
#ifdef _WIN32
      char *end=nullptr;
      unsigned long cpu=std::strtoul(argv[2],&end,10);
      if (*end||cpu>=sizeof(DWORD_PTR)*8||!SetProcessAffinityMask(GetCurrentProcess(),DWORD_PTR(1)<<cpu))return 2;
      std::printf("AFFINITY logical_cpu=%lu\n",cpu);
#else
      return 2;
#endif
   }
   unsigned count5=0,count7=0;
   for (unsigned ep=0;ep<65536;ep++) {
      Block5 block{};
      for (unsigned c=0;c<2;c++) {
         unsigned a=c?(ep*37)&255:ep&255,b=c?(ep>>8)^((ep*13)&255):ep>>8;
         block.words[2*c]=a|(b<<8);
         for (unsigned i=0;i<16;i++)selector(block,c,i,(i+ep+c)%8);
      }
      for (unsigned shape=0;shape<16;shape++) {block.width=1+shape%4;block.height=1+shape/4;check5(block,count5++);}
   }
   for (unsigned i=0;i<262144;i++) {
      Block5 block=block5(i%5,i);block.width=1+next_random()%4;block.height=1+next_random()%4;
      check5(block,count5++);
   }
   for (unsigned i=0;i<65536;i++) {check7(block7(i%9,i),count7++);}
   for (unsigned alpha=0;alpha<256;alpha++) {
      Block7 block=block7(5,alpha);
      for (unsigned i=0;i<64;i++) block[4*i+3]=alpha;
      check7(block,count7++);
   }
   std::printf("PARITY bc5=%u bc7=%u bit_exact=1\n",count5,count7);std::fflush(stdout);
   const char *names5[]={"bc5-solid","bc5-narrow","bc5-wide","bc5-mixed","bc5-random"};
   const char *names7[]={"bc7-solid","bc7-gradient","bc7-alpha","bc7-noise","bc7-valid-modes",
      "bc7-solid-alpha","bc7-near-solid","bc7-tied-colors","bc7-alpha-edge"};
   for (unsigned codec=0;codec<2;codec++) {
      std::vector<std::array<uint32_t,4>> old_blocks,new_blocks;
      unsigned footprint=codec?8:4,columns=16,per_group=512,width=columns*footprint,groups=codec?9:5;
      std::vector<unsigned char> rgba(width*(per_group*groups/columns*footprint)*4);
      for (unsigned family=0;family<groups;family++) {
         std::vector<Block5> blocks5;std::vector<Block7> blocks7;
         for (unsigned i=0;i<per_group;i++) {
            std::array<uint32_t,4> old,current;unsigned block_index=family*per_group+i;
            unsigned bx=block_index%columns,by=block_index/columns;
            if (!codec) {
               Block5 block=block5(family,i);blocks5.push_back(block);
               baseline_bc5(block.words,4,4,old.data());candidate_bc5(block.words,4,4,current.data());
               for (unsigned c=0;c<2;c++) {
                  unsigned a=block.words[2*c]&255,b=(block.words[2*c]>>8)&255;
                  for (unsigned p=0;p<16;p++) {
                     unsigned bit=16+3*p,q=block.words[2*c+bit/32]>>(bit%32);
                     if (bit%32>29)q|=block.words[2*c+bit/32+1]<<(32-bit%32);q&=7;
                     unsigned scaled=q==0?a*35:q==1?b*35:a>b?(a*(8-q)+b*(q-1))*5:q<6?(a*(6-q)+b*(q-1))*7:q==6?0:8925;
                     unsigned offset=((by*4+p/4)*width+bx*4+p%4)*4;
                     rgba[offset+c]=static_cast<unsigned char>((scaled+17)/35);rgba[offset+3]=255;
                  }
               }
            } else {
               Block7 block=block7(family,i);blocks7.push_back(block);
               baseline_bc7(block.data(),old.data());candidate_bc7(block.data(),current.data());
               for (unsigned y=0;y<8;y++) for (unsigned x=0;x<8;x++) for (unsigned c=0;c<4;c++)
                  rgba[((by*8+y)*width+bx*8+x)*4+c]=static_cast<unsigned char>(block[(y*8+x)*4+c]);
            }
            if (old!=current)return 1;old_blocks.push_back(old);new_blocks.push_back(current);
         }
         if (!codec)bench(names5[family],blocks5,
            [](const Block5 &b,uint32_t *out){baseline_bc5(b.words,b.width,b.height,out);},
            [](const Block5 &b,uint32_t *out){candidate_bc5(b.words,b.width,b.height,out);});
         else bench(names7[family],blocks7,
            [](const Block7 &b,uint32_t *out){baseline_bc7(b.data(),out);},
            [](const Block7 &b,uint32_t *out){candidate_bc7(b.data(),out);});
      }
      const std::string stem=std::string(argv[1])+(codec?"/bc7":"/bc5");
      write_astc(stem+"-baseline.astc",footprint,columns,old_blocks);
      write_astc(stem+"-candidate.astc",footprint,columns,new_blocks);
      std::ofstream file(stem+".rgba",std::ios::binary);file.write(reinterpret_cast<const char *>(rgba.data()),rgba.size());
   }
   std::puts("PASS astc_host_optimization gpu_tested=0");return 0;
}
