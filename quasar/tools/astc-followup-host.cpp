#ifdef QASTC_ROUND2_BUILD
#define QASTC_ROUND2
#endif
#include "quasar_bc_decode.h"
#include "quasar_astc_experiment.h"
#include "bc7-astc-structure.h"
#include "quasar_astc_bc5.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <fstream>
#include <chrono>

int main(int argc,char **argv)
{
    if (argc!=7) return 2;
    unsigned w=std::strtoul(argv[3],nullptr,10),h=std::strtoul(argv[4],nullptr,10);
    bool bc5=!std::strcmp(argv[5],"bc5"),candidate=!std::strcmp(argv[6],"candidate");
    bool structure=!std::strcmp(argv[6],"structure");
    bool cooperative=!std::strcmp(argv[6],"cooperative");
    if (!w||!h||w>4096||h>4096) return 2;
    unsigned bw=(w+3)/4,bh=(h+3)/4;
    std::vector<uint> words(static_cast<size_t>(bw)*bh*4),output(words.size());
    std::ifstream input(argv[1],std::ios::binary);
    if (!input.read(reinterpret_cast<char *>(words.data()),words.size()*4)||input.peek()!=EOF) return 2;
    auto started=std::chrono::steady_clock::now();
    for (unsigned by=0;by<bh;by++) for (unsigned bx=0;bx<bw;bx++) {
        unsigned offset=(by*bw+bx)*4;uint block[4];std::memcpy(block,words.data()+offset,16);
        int decoded[64];quasar_bc_decode(block,bc5?2:6,decoded);uint pixels[64];
        for (unsigned i=0;i<64;i++) {
            unsigned p=i/4,x=p%4,y=p/4;
            if (x>=w-bx*4) x=w-bx*4-1;if (y>=h-by*4) y=h-by*4-1;
            int value=decoded[(y*4+x)*4+i%4];pixels[i]=bc5?(value+17)/35:value;
        }
        AstcBlock encoded;
        if (bc5&&!std::strcmp(argv[6],"fast8")) encoded=quasar_astc_bc5_fast8(pixels);
        else if (bc5&&!std::strcmp(argv[6],"palette")) {
            encoded=quasar_astc_bc5_palette(block,w-bx*4u<4u?w-bx*4u:4u,h-by*4u<4u?h-by*4u:4u);
        } else if (cooperative) {
            quasar_bc7_state state=quasar_bc7_prepare(block);
            if (state.valid&&state.subsets==1) {
                uint score;encoded=structure_single(pixels,state,state.secondary>0,score);
#ifdef QASTC_SINGLE5
                if (state.secondary>0) encoded=structure_choose_single5(pixels,state);
#endif
            }
            else encoded=quasar_astc_bc7_structure(pixels,state);
        } else encoded=bc5?(candidate?quasar_astc_encode_rg(pixels):astc_encode_ldr(pixels,2u)):
            structure?quasar_astc_bc7_structure(pixels,quasar_bc7_prepare(block)):
            candidate?quasar_astc_encode_bc7_fast(pixels,block[0]):astc_encode_bc7(pixels,block[0]);
        std::memcpy(output.data()+offset,encoded.word,16);
    }
    double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();
    unsigned char header[16]={0x13,0xab,0xa1,0x5c,4,4,1,0,0,0,0,0,0,1,0,0};
    for (unsigned i=0;i<3;i++) {header[7+i]=w>>(8*i);header[10+i]=h>>(8*i);}
    std::ofstream file(argv[2],std::ios::binary);file.write(reinterpret_cast<char *>(header),16);
    file.write(reinterpret_cast<const char *>(output.data()),output.size()*4);
    std::printf("astc_host codec=%s encoder=%s size=%ux%u cpu_host_ms=%.6f gpu_tested=0\n",argv[5],argv[6],w,h,ms);
    return file?0:2;
}
