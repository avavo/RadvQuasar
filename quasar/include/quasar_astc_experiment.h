/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_ASTC_EXPERIMENT_H
#define QUASAR_ASTC_EXPERIMENT_H
#include "bc_astc_pack.h"
#ifdef __cplusplus
#define QASTC_ARRAY(T,n,s) const T (&n)[s]
#define QASTC_REF(T,n) T &n
#else
#define QASTC_ARRAY(T,n,s) T n[s]
#define QASTC_REF(T,n) inout T n
#endif

uint quasar_astc_weight6(uint rank)
{
    return rank == 0u ? 0u : rank == 1u ? 12u : rank == 2u ? 25u : rank == 3u ? 39u : rank == 4u ? 52u : 64u;
}

uint quasar_astc_endpoint6(uint value)
{
    uint q=(value*63u+127u)/255u;
    return (q<<2u)|(q>>4u);
}

AstcBlock quasar_astc_pack_rg6(QASTC_ARRAY(uint,ep,8),QASTC_ARRAY(uint,weights,32))
{
    AstcBlock block,packed;
    for (uint i=0u;i<4u;i++) {block.word[i]=0u;packed.word[i]=0u;}
    block.word[0]=0x443u|(4u<<13u);
    for (uint i=0u;i<4u;i++) astc_write(block,17u+i*6u,(ep[i]*63u+127u)/255u,6u);
    astc_write(block,42u,3u,2u);
    uint offset=0u;
    for (uint i=0u;i<32u;i+=5u) {
        uint code[5],trit=0u,power=1u;
        for (uint j=0u;j<5u;j++) {
            uint q=i+j<32u?weights[i+j]:0u;
            code[j]=q<3u?2u*q:11u-2u*q;
            trit+=(code[j]>>1u)*power;power*=3u;
        }
        uint table=astc_trits[trit];
        for (uint j=0u;j<5u&&i+j<32u;j++) {
            astc_write(packed,offset,code[j],1u);offset++;
            uint bits=j==2u||j==4u?1u:2u;
            uint position=j==0u?0u:j==1u?2u:j==2u?4u:j==3u?5u:7u;
            astc_write(packed,offset,table>>position,bits);offset+=bits;
        }
    }
    for (uint i=0u;i<3u;i++) block.word[3u-i]|=bitfieldReverse(packed.word[i]);
    return block;
}

AstcBlock quasar_astc_encode_rg(QASTC_ARRAY(uint,pixels,64))
{
    uint narrow_lo[2],narrow_hi[2];
    for (uint c=0u;c<2u;c++) {narrow_lo[c]=255u;narrow_hi[c]=0u;}
    for (uint i=0u;i<16u;i++) for (uint c=0u;c<2u;c++) {
        uint v=pixels[4u*i+c];narrow_lo[c]=v<narrow_lo[c]?v:narrow_lo[c];narrow_hi[c]=v>narrow_hi[c]?v:narrow_hi[c];
    }
    if (narrow_hi[0]-narrow_lo[0]<=32u&&narrow_hi[1]-narrow_lo[1]<=32u) return astc_encode_rg(pixels);
    uint scores[2],endpoints[16],all_weights[64];
    for (uint kind=0u;kind<2u;kind++) {
        scores[kind]=0u;
        for (uint i=0u;i<8u;i++) endpoints[kind*8u+i]=0u;
        for (uint c=0u;c<2u;c++) {
            uint lo=255u,hi=0u;
            for (uint i=0u;i<16u;i++) {uint v=pixels[4u*i+c];lo=v<lo?v:lo;hi=v>hi?v:hi;}
            uint best=0xffffffffu,scale=kind==0u?4u:5u;
            for (uint pass=0u;pass<3u;pass++) {
                uint a=kind==0u?lo:quasar_astc_endpoint6(lo),b=kind==0u?hi:quasar_astc_endpoint6(hi);
                uint error=0u,maximum=0u,chosen[16];
                int aa=0,ab=0,cc=0,d=0,e=0;
                for (uint i=0u;i<16u;i++) {
                    uint minimum=0xffffffffu,best_q=0u;
                    for (uint q=0u;q<=scale;q++) {
                        uint weight=kind==0u?q*16u:quasar_astc_weight6(q);
                        int delta=int((a*(64u-weight)+b*weight+32u)>>6u)-int(pixels[4u*i+c]);
                        uint squared=uint(delta*delta);
                        if (squared<minimum) {minimum=squared;best_q=q;}
                    }
                    chosen[i]=best_q;error+=minimum;maximum=minimum>maximum?minimum:maximum;
                    int q=int(best_q),u=int(scale)-q,v=int(pixels[4u*i+c]);
                    aa+=u*u;ab+=u*q;cc+=q*q;d+=v*u;e+=v*q;
                }
                uint score=error+16u*maximum;
                if (score<best) {
                    best=score;endpoints[kind*8u+2u*c]=lo;endpoints[kind*8u+2u*c+1u]=hi;
                    for (uint i=0u;i<16u;i++) all_weights[kind*32u+2u*i+c]=chosen[i];
                }
                int det=aa*cc-ab*ab;
                if (det>0) {
                    int left=(int(scale)*(d*cc-e*ab)+det/2)/det;
                    int right=(int(scale)*(e*aa-d*ab)+det/2)/det;
                    lo=uint(left<0?0:left>255?255:left);hi=uint(right<0?0:right>255?255:right);
                }
            }
            scores[kind]+=best;
        }
    }
    uint selected=scores[1]<scores[0]?1u:0u,ep[8],weights[32];
    for (uint i=0u;i<8u;i++) ep[i]=endpoints[selected*8u+i];
    for (uint i=0u;i<32u;i++) weights[i]=all_weights[selected*32u+i];
    return selected==0u?astc_pack_rg5(ep,weights):quasar_astc_pack_rg6(ep,weights);
}

uint quasar_astc_error(QASTC_ARRAY(uint,pixels,64),QASTC_ARRAY(uint,ep,8),QASTC_ARRAY(uint,weights,32),
                      bool alpha,bool dual,uint component)
{
    return astc_fit_plane_error(pixels,ep,weights,alpha,dual,component);
}

AstcBlock quasar_astc_encode_bc7_fast(QASTC_ARRAY(uint,pixels,64),uint source)
{
    uint lo[4],hi[4];
    for (uint c=0u;c<4u;c++) {lo[c]=255u;hi[c]=0u;}
    for (uint i=0u;i<16u;i++) for (uint c=0u;c<4u;c++) {
        uint v=pixels[4u*i+c];lo[c]=v<lo[c]?v:lo[c];hi[c]=v>hi[c]?v:hi[c];
    }
    bool alpha=lo[3]<255u;uint best_score=0xffffffffu;
    AstcBlock best;
    uint rotation=(source&31u)==16u?(source>>5u)&3u:(source&63u)==32u?(source>>6u)&3u:0u;
    uint independent=rotation==0u?3u:rotation-1u;
    for (uint candidate=0u;candidate<(alpha||rotation!=0u?3u:2u);candidate++) {
        bool dual=candidate==2u,quant_alpha=alpha||dual;uint ep[8],weights[32];
        for (uint c=0u;c<4u;c++) {ep[2u*c]=lo[c];ep[2u*c+1u]=hi[c];}
        if (candidate!=0u) {
            uint first=0u,second=0u;
            for (uint pass=0u;pass<2u;pass++) {
                uint maximum=0u;
                for (uint i=0u;i<16u;i++) {
                    uint distance=0u;
                    for (uint c=0u;c<4u;c++) if (!dual||c!=independent) {
                        int delta=int(pixels[4u*i+c])-int(pixels[4u*first+c]);
                        distance+=uint(delta*delta)*(c==3u?8u:1u);
                    }
                    if (distance>maximum) {maximum=distance;second=i;}
                }
                if (pass==0u) first=second;
            }
            for (uint c=0u;c<4u;c++) if (!dual||c!=independent) {ep[2u*c]=pixels[4u*first+c];ep[2u*c+1u]=pixels[4u*second+c];}
        }
        uint sum0=0u,sum1=0u;
        for (uint c=0u;c<3u;c++) {sum0+=astc_endpoint_value(ep[2u*c],quant_alpha);sum1+=astc_endpoint_value(ep[2u*c+1u],quant_alpha);}
        if (sum0>sum1) for (uint c=0u;c<4u;c++) {uint tmp=ep[2u*c];ep[2u*c]=ep[2u*c+1u];ep[2u*c+1u]=tmp;}
        uint decoded_ep[8];
        for (uint c=0u;c<8u;c++) decoded_ep[c]=astc_endpoint_value(ep[c],quant_alpha);
        for (uint i=0u;i<32u;i++) weights[i]=0u;
        for (uint i=0u;i<16u;i++) for (uint plane=0u;plane<(dual?2u:1u);plane++) {
            uint best_error=0xffffffffu,best_q=0u,count=dual?4u:16u;
            int projection=0,length=0;
            for (uint c=0u;c<4u;c++) if (!dual||((c==independent)==(plane==1u))) {
                int delta=int(decoded_ep[2u*c+1u])-int(decoded_ep[2u*c]);
                int factor=c==3u?8:1;
                projection+=(int(pixels[4u*i+c])-int(decoded_ep[2u*c]))*delta*factor;
                length+=delta*delta*factor;
            }
            for (uint q=0u;q<count;q++) {
                uint raw=(q*255u+(count-1u)/2u)/(count-1u),weight=astc_weight_value(raw,dual);
                int distance=projection*64-length*int(weight);
                uint error=uint(distance<0?-distance:distance);
                if (!dual||((independent==3u)==(plane==1u))) {
                    uint value=(decoded_ep[6]*(64u-weight)+decoded_ep[7]*weight+32u)>>6u;
                    if ((value>=128u)!=(pixels[4u*i+3u]>=128u)) error+=134217728u;
                    if ((pixels[4u*i+3u]==0u||pixels[4u*i+3u]==255u)&&value!=pixels[4u*i+3u]) error+=67108864u;
                }
                if (error<best_error) {best_error=error;best_q=raw;}
            }
            weights[dual?2u*i+plane:i]=best_q;
        }
        uint score=quasar_astc_error(pixels,ep,weights,quant_alpha,dual,independent);
        if (score<best_score) {best_score=score;best=astc_pack_rgba_plane(ep,weights,quant_alpha,dual,independent);}
    }
    uint index=(source&255u)==128u?(source>>8u)&63u:(source&15u)==8u?(source>>4u)&63u:(source&3u)==2u?(source>>2u)&63u:64u;
    if (index<64u&&best_score>1024u) for (uint i=0u;i<2u;i++) {
        uint score;AstcBlock block=astc_encode_two_partitions(pixels,astc_bc7_partitions[2u*index+i],score);
        if (score<best_score) {best_score=score;best=block;}
    }
    return best;
}
#undef QASTC_ARRAY
#undef QASTC_REF
#endif
