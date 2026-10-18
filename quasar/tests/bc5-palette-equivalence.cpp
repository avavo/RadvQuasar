#include "quasar_astc_bc5.h"
#include <cstdio>
#include <cstring>
int main()
{
    uint rng=0x54d293b1u;
    for (uint test=0;test<65536u;test++) {
        uint words[4];for (uint &v:words) {rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;v=rng;}
        if (test%4u==0u) words[0]=(words[0]&0xffff0000u)|((test%256u)*257u);
        if (test%4u==1u) words[2]=(words[2]&0xffff0000u)|((test%250u)*257u+1u);
        uint width=test%4u+1u,height=(test/4u)%4u+1u;
        int decoded[64];quasar_bc_decode(words,2,decoded);uint pixels[64];
        for (uint i=0u;i<64u;i++) {
            uint p=i/4u,x=p%4u<width?p%4u:width-1u,y=p/4u<height?p/4u:height-1u;
            pixels[i]=uint((decoded[(y*4u+x)*4u+i%4u]+17)/35);
        }
        AstcBlock old=quasar_astc_encode_rg(pixels),candidate=quasar_astc_bc5_palette(words,width,height);
        if (std::memcmp(old.word,candidate.word,16)) {
            std::printf("bc5_palette=FAIL test=%u width=%u height=%u words=%08x,%08x,%08x,%08x\n",test,width,height,words[0],words[1],words[2],words[3]);return 1;
        }
    }
    std::puts("bc5_palette=PASS blocks=65536 byte_identical=1 npot=1 constant_channel=1 narrow_channel=1 gpu_tested=0");
}
