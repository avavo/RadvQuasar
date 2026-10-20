/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 Lee Gao */
#ifndef QUASAR_ASTC_BC5_H
#define QUASAR_ASTC_BC5_H
#include "quasar_bc_decode.h"
#include "quasar_astc_experiment.h"
#ifdef __cplusplus
#define QBC5_WORDS const uint words[4]
#define QBC5_PIXELS const uint (&pixels)[64]
#else
#define QBC5_WORDS uint words[4]
#define QBC5_PIXELS uint pixels[64]
#endif
AstcBlock quasar_astc_bc5_palette(QBC5_WORDS,uint width,uint height)
{
    uint palette[16],histogram[16],selectors[32],low[2],high[2];
    for (uint i=0u;i<16u;i++) histogram[i]=0u;
    for (uint c=0u;c<2u;c++) {
        uint a=words[2u*c]&255u,b=(words[2u*c]>>8u)&255u;low[c]=255u;high[c]=0u;
        for (uint q=0u;q<8u;q++) {
            uint v=q==0u?a*35u:q==1u?b*35u:a>b?(a*(8u-q)+b*(q-1u))*5u:
                q<6u?(a*(6u-q)+b*(q-1u))*7u:q==6u?0u:8925u;
            palette[8u*c+q]=(v+17u)/35u;
        }
        for (uint i=0u;i<16u;i++) {
            uint x=i%4u<width?i%4u:width-1u,y=i/4u<height?i/4u:height-1u;
            uint q=quasar_bc_field(words,int(c*64u+16u+3u*(4u*y+x)),3);
            selectors[2u*i+c]=q;histogram[8u*c+q]++;
            uint v=palette[8u*c+q];low[c]=v<low[c]?v:low[c];high[c]=v>high[c]?v:high[c];
        }
    }
    if (high[0]-low[0]<=32u&&high[1]-low[1]<=32u) {
        uint rgba[64];for (uint i=0u;i<16u;i++) {
            rgba[4u*i]=palette[selectors[2u*i]];rgba[4u*i+1u]=palette[8u+selectors[2u*i+1u]];
            rgba[4u*i+2u]=0u;rgba[4u*i+3u]=255u;
        }
        return astc_encode_rg(rgba);
    }
    uint scores[2],endpoints[8],ranks[32];
    for (uint kind=0u;kind<2u;kind++) {
        scores[kind]=0u;
        for (uint c=0u;c<2u;c++) {
            uint lo=low[c],hi=high[c],best=0xffffffffu,scale=kind==0u?4u:5u;
            for (uint pass=0u;pass<3u;pass++) {
                uint a=kind==0u?lo:quasar_astc_endpoint6(lo),b=kind==0u?hi:quasar_astc_endpoint6(hi);
                uint error=0u,maximum=0u,chosen[8];int aa=0,ab=0,cc=0,d=0,e=0;
                uint curve[6];
                for (uint q=0u;q<=scale;q++) {
                    uint weight=kind==0u?q*16u:quasar_astc_weight6(q);
                    curve[q]=(a*(64u-weight)+b*weight+32u)>>6u;
                }
                for (uint i=0u;i<8u;i++) {
                    uint best_q=0u;int count=int(histogram[8u*c+i]),v=int(palette[8u*c+i]);
                    for (uint q=0u;q<scale;q++) if (a<=b?2u*uint(v)>curve[q]+curve[q+1u]:2u*uint(v)<curve[q]+curve[q+1u]) best_q++;
                    while (best_q>0u&&curve[best_q]==curve[best_q-1u]) best_q--;
                    int delta=int(curve[best_q])-v;uint minimum=uint(delta*delta);
                    chosen[i]=best_q;error+=minimum*uint(count);
                    if (count>0&&minimum>maximum) maximum=minimum;
                    int q=int(best_q),u=int(scale)-q;
                    aa+=count*u*u;ab+=count*u*q;cc+=count*q*q;d+=count*v*u;e+=count*v*q;
                }
                uint score=error+16u*maximum;
                if (score<best) {
                    best=score;endpoints[4u*kind+2u*c]=lo;endpoints[4u*kind+2u*c+1u]=hi;
                    for (uint i=0u;i<8u;i++) ranks[16u*kind+8u*c+i]=chosen[i];
                }
                int det=aa*cc-ab*ab;
                if (det>0) {
                    int a=(int(scale)*(d*cc-e*ab)+det/2)/det,b=(int(scale)*(e*aa-d*ab)+det/2)/det;
                    lo=uint(a<0?0:a>255?255:a);hi=uint(b<0?0:b>255?255:b);
                }
            }
            scores[kind]+=best;
        }
    }
    uint selected=scores[1]<scores[0]?1u:0u,ep[8],weights[32];
    for (uint i=0u;i<8u;i++) ep[i]=i<4u?endpoints[4u*selected+i]:0u;
    for (uint i=0u;i<32u;i++) weights[i]=ranks[16u*selected+8u*(i%2u)+selectors[i]];
    return selected==0u?astc_pack_rg5(ep,weights):quasar_astc_pack_rg6(ep,weights);
}
AstcBlock quasar_astc_bc5_fast8(QBC5_PIXELS)
{
    uint lo[2],hi[2];for (uint c=0u;c<2u;c++) {lo[c]=255u;hi[c]=0u;}
    for (uint i=0u;i<16u;i++) for (uint c=0u;c<2u;c++) {
        uint v=pixels[4u*i+c];lo[c]=v<lo[c]?v:lo[c];hi[c]=v>hi[c]?v:hi[c];
    }
    if (hi[0]-lo[0]<=32u&&hi[1]-lo[1]<=32u) return astc_encode_rg(pixels);
    AstcBlock block;for (uint i=0u;i<4u;i++) block.word[i]=0u;
    block.word[0]=0x453u|(4u<<13u);astc_write(block,30u,3u,2u);
    for (uint c=0u;c<2u;c++) {
        uint a=(lo[c]*7u+127u)/255u,b=(hi[c]*7u+127u)/255u;
        astc_write(block,17u+6u*c,a,3u);astc_write(block,20u+6u*c,b,3u);
        a=(a<<5u)|(a<<2u)|(a>>1u);b=(b<<5u)|(b<<2u)|(b>>1u);
        for (uint i=0u;i<16u;i++) {
            uint best=0xffffffffu,chosen=0u;
            for (uint q=0u;q<8u;q++) {
                uint w=q*9u+(q>=4u?1u:0u),v=(a*(64u-w)+b*w+32u)>>6u;
                int delta=int(v)-int(pixels[4u*i+c]);uint error=uint(delta*delta);
                if (error<best) {best=error;chosen=q;}
            }
            astc_write(block,128u-3u*(2u*i+c+1u),bitfieldReverse(chosen)>>29u,3u);
        }
    }
    return block;
}
#ifdef __cplusplus
#define QBC5_ARRAY(T,n,s) const T (&n)[s]
#else
#define QBC5_ARRAY(T,n,s) T n[s]
#endif

uint quasar_astc_bc5_count(uint first,uint second,uint rank)
{
    uint pattern=rank*0x09249249u;
    uint a=~(first^pattern),b=~(second^pattern);
    a&=(a>>1u)&(a>>2u)&0x09249249u;
    b&=(b>>1u)&(b>>2u)&0x00009249u;
#ifdef __cplusplus
    return uint(__builtin_popcount(a)+__builtin_popcount(b));
#else
    return uint(bitCount(a)+bitCount(b));
#endif
}

AstcBlock quasar_astc_bc5_narrow(QBC5_ARRAY(uint,palette,16),QBC5_ARRAY(uint,counts,16),
                                QBC5_ARRAY(uint,selectors,32),QBC5_ARRAY(uint,low,2),
                                QBC5_ARRAY(uint,high,2))
{
    uint ep[8],fallback_ep[8],best_ranks[16],fallback_ranks[16];
    for (uint i=0u;i<8u;i++) {ep[i]=0u;fallback_ep[i]=0u;}
    uint old_error=0u,best_error=0u;
    for (uint c=0u;c<2u;c++) {
        uint lo=low[c],hi=high[c],range=hi-lo;
        fallback_ep[2u*c]=lo;fallback_ep[2u*c+1u]=hi;
        for (uint i=0u;i<8u;i++) {
            uint value=palette[8u*c+i];
            uint weight=range==0u?0u:((value-lo)*255u+range/2u)/range;
            fallback_ranks[8u*c+i]=weight;
            uint w=astc_weight_value(weight,true);
            int delta=int((lo*(64u-w)+hi*w+32u)>>6u)-int(value);
            old_error+=uint(delta*delta)*counts[8u*c+i];
        }
        ep[2u*c]=lo;ep[2u*c+1u]=hi;
        if (range==0u) {
            for (uint i=0u;i<8u;i++) best_ranks[8u*c+i]=0u;
        } else {
            uint channel_error=0xffffffffu;
            for (uint pass=0u;pass<4u;pass++) {
                uint curve[5],chosen[8],error=0u;
                for (uint q=0u;q<5u;q++) curve[q]=(lo*(4u-q)+hi*q+2u)>>2u;
                int aa=0,ab=0,cc=0,d=0,e=0;
                for (uint i=0u;i<8u;i++) {
                    uint best_q=0u,minimum=0xffffffffu;
                    int v=int(palette[8u*c+i]),count=int(counts[8u*c+i]);
                    for (uint q=0u;q<5u;q++) {
                        int delta=int(curve[q])-v;uint squared=uint(delta*delta);
                        if (squared<minimum) {minimum=squared;best_q=q;}
                    }
                    chosen[i]=best_q;error+=minimum*uint(count);
                    int q=int(best_q),u=4-q;
                    aa+=count*u*u;ab+=count*u*q;cc+=count*q*q;d+=count*v*u;e+=count*v*q;
                }
                if (error<channel_error) {
                    channel_error=error;ep[2u*c]=lo;ep[2u*c+1u]=hi;
                    for (uint i=0u;i<8u;i++) best_ranks[8u*c+i]=chosen[i];
                }
                int det=aa*cc-ab*ab;
                if (det>0) {
                    int left=(4*(d*cc-e*ab)+det/2)/det,right=(4*(e*aa-d*ab)+det/2)/det;
                    lo=uint(left<0?0:left>255?255:left);hi=uint(right<0?0:right>255?255:right);
                }
            }
            best_error+=channel_error;
        }
    }
    uint weights[32];
    bool fitted=best_error<old_error;
    for (uint i=0u;i<32u;i++) {
        uint index=8u*(i%2u)+selectors[i];
        weights[i]=fitted?best_ranks[index]:fallback_ranks[index];
    }
    return fitted?astc_pack_rg5(ep,weights):astc_pack_rgtc(fallback_ep,weights,true);
}

AstcBlock quasar_astc_bc5_blocks(QBC5_WORDS,uint width,uint height)
{
    uint palette[16],counts[16],selectors[32],low[2],high[2];
    for (uint c=0u;c<2u;c++) {
        uint a=words[2u*c]&255u,b=(words[2u*c]>>8u)&255u,first=0u,second=0u;
        for (uint q=0u;q<8u;q++) {
            uint v=q==0u?a*35u:q==1u?b*35u:a>b?(a*(8u-q)+b*(q-1u))*5u:
                q<6u?(a*(6u-q)+b*(q-1u))*7u:q==6u?0u:8925u;
            palette[8u*c+q]=(v+17u)/35u;
        }
        for (uint i=0u;i<16u;i++) {
            uint selector;
            if (i%4u>0u&&i%4u>=width) selector=selectors[2u*(i-1u)+c];
            else if (i/4u>0u&&i/4u>=height) selector=selectors[2u*(i-4u)+c];
            else selector=quasar_bc_field(words,int(c*64u+16u+3u*i),3);
            selectors[2u*i+c]=selector;
            if (i<10u) first|=selector<<(3u*i);
            else second|=selector<<(3u*(i-10u));
        }
        low[c]=255u;high[c]=0u;
        for (uint q=0u;q<8u;q++) {
            uint count=quasar_astc_bc5_count(first,second,q),v=palette[8u*c+q];
            counts[8u*c+q]=count;
            if (count>0u) {low[c]=v<low[c]?v:low[c];high[c]=v>high[c]?v:high[c];}
        }
    }
    if (high[0]-low[0]<=32u&&high[1]-low[1]<=32u)
        return quasar_astc_bc5_narrow(palette,counts,selectors,low,high);
    AstcBlock block;for (uint i=0u;i<4u;i++) block.word[i]=0u;
    block.word[0]=0x453u|(4u<<13u);astc_write(block,30u,3u,2u);
    for (uint c=0u;c<2u;c++) {
        uint a=(low[c]*7u+127u)/255u,b=(high[c]*7u+127u)/255u;
        astc_write(block,17u+6u*c,a,3u);astc_write(block,20u+6u*c,b,3u);
        a=(a<<5u)|(a<<2u)|(a>>1u);b=(b<<5u)|(b<<2u)|(b>>1u);
        uint curve[8],ranks[8];
        for (uint q=0u;q<8u;q++) {
            uint w=q*9u+(q>=4u?1u:0u);
            curve[q]=(a*(64u-w)+b*w+32u)>>6u;
        }
        for (uint i=0u;i<8u;i++) {
            uint v=2u*palette[8u*c+i];
            bool upper=v>curve[3]+curve[4];
            bool middle=v>(upper?curve[5]+curve[6]:curve[1]+curve[2]);
            uint threshold=upper?(middle?curve[6]+curve[7]:curve[4]+curve[5]):
                                   (middle?curve[2]+curve[3]:curve[0]+curve[1]);
            ranks[i]=a==b?0u:(upper?4u:0u)+(middle?2u:0u)+(v>threshold?1u:0u);
        }
        for (uint i=0u;i<16u;i++) {
            uint chosen=ranks[selectors[2u*i+c]];
            astc_write(block,128u-3u*(2u*i+c+1u),bitfieldReverse(chosen)>>29u,3u);
        }
    }
    return block;
}
#undef QBC5_ARRAY
#undef QBC5_WORDS
#undef QBC5_PIXELS
#endif
