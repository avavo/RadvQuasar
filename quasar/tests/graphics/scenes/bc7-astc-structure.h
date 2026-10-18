/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_ASTC_BC7_STRUCTURE_H
#define QUASAR_ASTC_BC7_STRUCTURE_H
#if defined(QASTC_KEEP_EXTRA_LOOP) && !defined(__cplusplus)
#extension GL_EXT_control_flow_attributes : require
#endif
#include "quasar_bc_decode.h"
#include "bc_astc_pack.h"
#ifndef QASTC_EXTRA_THRESHOLD
#define QASTC_EXTRA_THRESHOLD 65536u
#endif
#ifndef QASTC_RGB_LIMIT
#define QASTC_RGB_LIMIT 16384u
#endif
#ifndef QASTC_RGB_PENALTY
#define QASTC_RGB_PENALTY 16u
#endif
#ifdef __cplusplus
#define QASTC_TABLE(n,s) static const uint n[s]={
#define QASTC_END }
#define QASTC_ARRAY(T,n,s) const T (&n)[s]
#define QASTC_OUT(T,n,s) T (&n)[s]
#define QASTC_REF(T,n) T &n
#else
#define QASTC_TABLE(n,s) const uint n[s]=uint[s](
#define QASTC_END )
#define QASTC_ARRAY(T,n,s) T n[s]
#define QASTC_OUT(T,n,s) inout T n[s]
#define QASTC_REF(T,n) inout T n
#endif
#include "bc7-astc-partitions3.inc"
#ifdef QASTC_RECORD_SCORE
#ifdef __cplusplus
static uint final_block_score;
#else
uint final_block_score;
#endif
#endif
#ifdef QASTC_SINGLE5_CONSERVATIVE
#ifdef __cplusplus
static uint single_metrics[13];
#else
uint single_metrics[13];
#endif
#endif
#ifdef QASTC_EXTRA_PARTITIONS
#include "bc7-astc-partitions-extra.inc"
#endif

uint structure_endpoint(uint value,uint kind,bool code)
{
    if (kind==0u||kind==4u) return code?(value*15u+127u)/255u:17u*((value*15u+127u)/255u);
    if (kind==1u) return astc_endpoint_value(value,true);
    uint rank=(value*(kind==2u?39u:11u)+127u)/255u;
    if (kind==2u) return code?color40_code[rank]:color40_value[rank];
    return code?color12_code[rank]:color12_value[rank];
}

uint structure_weight_cost(int projection,int length,uint w,uint a,uint b,uint alpha,bool check_alpha)
{
    int distance=projection*64-length*int(w);uint cost=uint(distance<0?-distance:distance);
    if (check_alpha) {
        uint value=a*(64u-w)+b*w;
        if (alpha>=128u?value<8192u:value>8128u) cost+=134217728u;
        if ((alpha==0u||alpha==255u)&&value!=alpha*64u) cost+=67108864u;
    }
    return cost;
}

uint structure_direct_rank(int projection,int length,uint count)
{
    int position=projection*128;
    uint rank=position>length*64?(count==4u?2u:4u):0u;
    if (count==8u) rank+=position>length*(rank==0u?27:101)?2u:0u;
    int boundary=count==4u?(rank==0u?21:107):rank==0u?9:rank==2u?45:rank==4u?83:119;
    return rank+uint(position>length*boundary);
}

uint structure_weights(QASTC_ARRAY(uint,pixels,64),QASTC_ARRAY(uint,ep,8),uint mask,uint part,uint parts,
                       uint count,bool dual,uint component,QASTC_OUT(uint,weights,32))
{
    uint score=0u;
#ifdef QASTC_SINGLE5_CONSERVATIVE
    for (uint i=0u;i<13u;i++) single_metrics[i]=0u;
#endif
#ifdef QASTC_ROUND2
    uint maximum_rgb=0u;
#endif
    for (uint i=0u;i<16u;i++) {
        if (parts>1u&&((mask>>(2u*i))&3u)!=part) continue;
        for (uint plane=0u;plane<(dual?2u:1u);plane++) {
            int projection=0,length=0;
            for (uint c=0u;c<4u;c++) if (!dual||((c==component)==(plane==1u))) {
                int d=int(ep[2u*c+1u])-int(ep[2u*c]),factor=c==3u?8:1;
                length+=d*d*factor;projection+=(int(pixels[4u*i+c])-int(ep[2u*c]))*d*factor;
            }
            uint best=0xffffffffu,chosen=0u;
            int center=length==0?0:(projection*15+length/2)/length;
            center=center<0?0:center>15?15:center;
#ifdef QASTC_WEIGHT_DIRECT
            if (!dual&&(count==4u||count==8u)&&ep[6]==ep[7]) chosen=structure_direct_rank(projection,length,count);
            else
#endif
            for (uint pass=0u;pass<2u;pass++) {
                if (pass==1u&&(count!=16u||best<67108864u)) break;
                uint begin=count==16u&&pass==0u?uint(center>0?center-1:0):0u;
                uint end=count==16u&&pass==0u?uint(center<15?center+1:15):count-1u;
                for (uint q=begin;q<=end;q++) {
                    uint raw=(q*255u+(count-1u)/2u)/(count-1u);
                    uint w=count==4u?(q==0u?0u:q==1u?21u:q==2u?43u:64u):count==5u?q*16u:count==8u?q*9u+(q>=4u?1u:0u):astc_weight_value(raw,false);
                    uint cost=structure_weight_cost(projection,length,w,ep[6],ep[7],pixels[4u*i+3u],!dual||((component==3u)==(plane==1u)));
                    if (cost<best) {best=cost;chosen=q;}
                }
            }
            weights[dual?2u*i+plane:i]=chosen;
        }
        for (uint c=0u;c<4u;c++) {
            uint q=weights[dual?2u*i+(c==component?1u:0u):i];
            uint w=count==4u?(q==0u?0u:q==1u?21u:q==2u?43u:64u):count==5u?q*16u:count==8u?q*9u+(q>=4u?1u:0u):astc_weight_value((q*255u+7u)/15u,false);
            uint value=(ep[2u*c]*(64u-w)+ep[2u*c+1u]*w+32u)>>6u;
            int delta=int(value)-int(pixels[4u*i+c]);score+=uint(delta*delta)*(c==3u?8u:1u);
#ifdef QASTC_SINGLE5_CONSERVATIVE
            uint absolute=uint(delta<0?-delta:delta),channel=c<3u?0u:1u;
            single_metrics[channel]=single_metrics[channel]>absolute?single_metrics[channel]:absolute;
            single_metrics[2u+channel]+=absolute;single_metrics[4u+channel]+=uint(delta*delta);
            if (c==3u) for (uint q=0u;q<7u;q++) {
                uint cut=q==0u?1u:q==1u?26u:q==2u?64u:q==3u?128u:q==4u?192u:q==5u?230u:254u;
                single_metrics[6u+q]+=uint((value>=cut)!=(pixels[4u*i+c]>=cut));
            }
#endif
#ifdef QASTC_ROUND2
            if (c<3u&&uint(delta*delta)>maximum_rgb) maximum_rgb=uint(delta*delta);
#endif
            if (c==3u) {
                uint raw=ep[6]*(64u-w)+ep[7]*w;
                if (pixels[4u*i+c]>=128u?raw<8192u:raw>8128u) score+=16777216u;
                if ((pixels[4u*i+c]==0u||pixels[4u*i+c]==255u)&&value!=pixels[4u*i+c]) score+=8388608u;
            }
        }
    }
#ifdef QASTC_ROUND2
    if (maximum_rgb>QASTC_RGB_LIMIT) score+=QASTC_RGB_PENALTY*(maximum_rgb-QASTC_RGB_LIMIT);
#endif
    return score;
}

AstcBlock structure_single(QASTC_ARRAY(uint,pixels,64),quasar_bc7_state state,bool dual,QASTC_REF(uint,score))
{
    uint ep[8],decoded[8],weights[32];
    for (uint c=0u;c<4u;c++) for (uint e=0u;e<2u;e++) {
        uint channel=state.rotation>0?(c==3u?uint(state.rotation-1):c==uint(state.rotation-1)?3u:c):c;
        ep[2u*c+e]=(state.endpoints[e]>>(8u*channel))&255u;
    }
    bool alpha=ep[6]<255u||ep[7]<255u||dual;
    uint sum0=0u,sum1=0u;
    for (uint c=0u;c<3u;c++) {sum0+=astc_endpoint_value(ep[2u*c],alpha);sum1+=astc_endpoint_value(ep[2u*c+1u],alpha);}
    if (sum0>sum1) for (uint c=0u;c<4u;c++) {uint v=ep[2u*c];ep[2u*c]=ep[2u*c+1u];ep[2u*c+1u]=v;}
    for (uint i=0u;i<8u;i++) decoded[i]=astc_endpoint_value(ep[i],alpha);
    for (uint i=0u;i<32u;i++) weights[i]=0u;
    uint component=state.rotation>0?uint(state.rotation-1):3u;
    score=structure_weights(pixels,decoded,0u,0u,1u,dual?4u:16u,dual,component,weights);
    for (uint i=0u;i<32u;i++) weights[i]=(weights[i]*255u+(dual?1u:7u))/(dual?3u:15u);
    return astc_pack_rgba_plane(ep,weights,alpha,dual,component);
}

#if defined(QASTC_ALPHA5) || defined(QASTC_SINGLE5)
AstcBlock structure_single5(QASTC_ARRAY(uint,pixels,64),quasar_bc7_state state,QASTC_REF(uint,score))
{
    uint ep[8],codes[8],packed[8],weights[32],sum0=0u,sum1=0u;
    for (uint c=0u;c<4u;c++) for (uint e=0u;e<2u;e++) {
        uint channel=state.rotation>0?(c==3u?uint(state.rotation-1):c==uint(state.rotation-1)?3u:c):c;
        uint value=(state.endpoints[e]>>(8u*channel))&255u;
        codes[2u*c+e]=(value*15u+127u)/255u;ep[2u*c+e]=codes[2u*c+e]*17u;
    }
    for (uint c=0u;c<3u;c++) {sum0+=ep[2u*c];sum1+=ep[2u*c+1u];}
    if (sum0>sum1) for (uint c=0u;c<4u;c++) {
        uint value=ep[2u*c];ep[2u*c]=ep[2u*c+1u];ep[2u*c+1u]=value;
        value=codes[2u*c];codes[2u*c]=codes[2u*c+1u];codes[2u*c+1u]=value;
    }
    for (uint i=0u;i<8u;i++) packed[i]=i<4u?codes[2u*i]|(codes[2u*i+1u]<<4u):0u;
    for (uint i=0u;i<32u;i++) weights[i]=0u;
    uint component=state.rotation>0?uint(state.rotation-1):3u;
    score=structure_weights(pixels,ep,0u,0u,1u,5u,true,component,weights);
    AstcBlock block=astc_pack_rg5(packed,weights);
    block.word[0]=(block.word[0]&~(15u<<13u))|(12u<<13u);
    block.word[1]=(block.word[1]&~(3u<<19u))|(component<<19u);
    return block;
}
#endif

#ifdef QASTC_SINGLE5
AstcBlock structure_choose_single5(QASTC_ARRAY(uint,pixels,64),quasar_bc7_state state)
{
    uint score,error;AstcBlock best=structure_single(pixels,state,true,score);
#ifdef QASTC_SINGLE5_CONSERVATIVE
    uint previous[13];for (uint i=0u;i<13u;i++) previous[i]=single_metrics[i];
#endif
    AstcBlock candidate=structure_single5(pixels,state,error);bool accept=error<score;
#ifdef QASTC_SINGLE5_CONSERVATIVE
    for (uint i=0u;i<13u;i++) accept=accept&&single_metrics[i]<=previous[i];
#endif
    return accept?candidate:best;
}
#endif

void structure_write_integer(QASTC_REF(AstcBlock,block),QASTC_ARRAY(uint,values,18),uint count,uint bits,bool trit)
{
    uint offset=29u,group=trit?5u:3u;
    for (uint i=0u;i<count;i+=group) {
        uint index=0u,power=1u;
        for (uint j=0u;j<group;j++) {index+=(i+j<count?values[i+j]>>bits:0u)*power;power*=trit?3u:5u;}
        uint packed=trit?astc_trits[index]:astc_quints[index];
        for (uint j=0u;j<group&&i+j<count;j++) {
            astc_write(block,offset,values[i+j],bits);offset+=bits;
            uint extra=trit?(j==2u||j==4u?1u:2u):(j==0u?3u:2u);
            uint pos=trit?(j==0u?0u:j==1u?2u:j==2u?4u:j==3u?5u:7u):(j==0u?0u:j==1u?3u:5u);
            astc_write(block,offset,packed>>pos,extra);offset+=extra;
        }
    }
}

AstcBlock structure_partitioned(QASTC_ARRAY(uint,pixels,64),quasar_bc7_state state,uint parts,uint seed,uint mask,bool alpha,bool dense,QASTC_REF(uint,score))
{
    uint endpoints[24],weights[32];score=0u;
    for (uint i=0u;i<32u;i++) weights[i]=0u;
    uint kind=dense?4u:alpha?0u:parts==2u?2u:3u;
    for (uint part=0u;part<parts;part++) {
        uint population[3];for (uint i=0u;i<3u;i++) population[i]=0u;
        for (uint i=0u;i<16u;i++) if (((mask>>(2u*i))&3u)==part) population[(state.partitions>>(2u*i))&3u]++;
        uint source=population[1]>population[0]?1u:0u;if (population[2]>population[source]) source=2u;
        uint best=0xffffffffu;
        for (uint candidate=0u;candidate<2u;candidate++) {
            uint ep[8];
            for (uint c=0u;c<4u;c++) for (uint e=0u;e<2u;e++) ep[2u*c+e]=(state.endpoints[2u*source+e]>>(8u*c))&255u;
            if (candidate==1u) {
                uint first=0u,second=0u;
                for (uint i=0u;i<16u;i++) if (((mask>>(2u*i))&3u)==part) {first=i;break;}
                for (uint pass=0u;pass<2u;pass++) {
                    uint distance=0u;
                    for (uint i=0u;i<16u;i++) if (((mask>>(2u*i))&3u)==part) {
                        uint squared=0u;
                        for (uint c=0u;c<4u;c++) {int d=int(pixels[4u*i+c])-int(pixels[4u*first+c]);squared+=uint(d*d)*(c==3u?8u:1u);}
                        if (squared>distance) {distance=squared;second=i;}
                    }
                    if (pass==0u) first=second;
                }
                for (uint c=0u;c<4u;c++) {ep[2u*c]=pixels[4u*first+c];ep[2u*c+1u]=pixels[4u*second+c];}
            }
            if (alpha) {
                uint minimum=255u,maximum=0u;
                for (uint i=0u;i<16u;i++) if (((mask>>(2u*i))&3u)==part) {
                    uint a=pixels[4u*i+3u];minimum=a<minimum?a:minimum;maximum=a>maximum?a:maximum;
                }
                bool ascending=ep[6]<=ep[7];
                uint a=structure_endpoint(ep[6],kind,false),b=structure_endpoint(ep[7],kind,false);
                if ((minimum<128u&&a>=128u&&b>=128u)||minimum==0u) ep[ascending?6u:7u]=minimum;
                if ((maximum>=128u&&a<128u&&b<128u)||maximum==255u) ep[ascending?7u:6u]=maximum;
            }
            uint raw[8],sum0=0u,sum1=0u;
            for (uint c=0u;c<8u;c++) {raw[c]=ep[c];ep[c]=c>=6u&&!alpha?255u:structure_endpoint(ep[c],kind,false);}
            for (uint c=0u;c<3u;c++) {sum0+=ep[2u*c];sum1+=ep[2u*c+1u];}
            if (sum0>sum1) for (uint c=0u;c<4u;c++) {
                uint v=ep[2u*c];ep[2u*c]=ep[2u*c+1u];ep[2u*c+1u]=v;
                v=raw[2u*c];raw[2u*c]=raw[2u*c+1u];raw[2u*c+1u]=v;
            }
            uint local_weights[32];for (uint i=0u;i<32u;i++) local_weights[i]=weights[i];
            uint error=structure_weights(pixels,ep,mask,part,parts,dense?8u:4u,false,3u,local_weights);
            if (error<best) {
                best=error;
                for (uint i=0u;i<8u;i++) endpoints[8u*part+i]=raw[i];
                for (uint i=0u;i<32u;i++) weights[i]=local_weights[i];
            }
        }
        score+=best;
    }
    AstcBlock block;for (uint i=0u;i<4u;i++) block.word[i]=0u;
    block.word[0]=(dense?0x53u:0x42u)|((parts-1u)<<11u)|(seed<<13u)|((alpha?48u:32u)<<23u);
    if (alpha) {
        for (uint i=0u;i<16u;i++) astc_write(block,29u+4u*i,(endpoints[i]*15u+127u)/255u,4u);
    } else if (dense) {
        for (uint i=0u;i<12u;i++) astc_write(block,29u+4u*i,structure_endpoint(endpoints[(i/6u)*8u+i%6u],kind,true),4u);
    } else {
        uint codes[18];
        for (uint i=0u;i<18u;i++) codes[i]=i<parts*6u?structure_endpoint(endpoints[(i/6u)*8u+i%6u],kind,true):0u;
        structure_write_integer(block,codes,parts*6u,parts==2u?3u:2u,parts==3u);
    }
    uint bits=dense?3u:2u;
    for (uint i=0u;i<16u;i++) astc_write(block,128u-bits*(i+1u),bitfieldReverse(weights[i])>>(32u-bits),bits);
    return block;
}

#ifdef QASTC_EXTRA_PARTITIONS
void structure_extra(QASTC_ARRAY(uint,pixels,64),quasar_bc7_state state,bool alpha,QASTC_REF(AstcBlock,best),QASTC_REF(uint,best_score))
{
    uint score;
    uint selected_extra[6];for (uint i=0u;i<6u;i++) selected_extra[i]=i;
#ifdef QASTC_EXTRA_SELECT
    uint source_sum[12],source_count[3];
    for (uint i=0u;i<12u;i++) source_sum[i]=0u;
    for (uint i=0u;i<3u;i++) source_count[i]=0u;
    for (uint i=0u;i<16u;i++) {
        uint subset=(state.partitions>>(2u*i))&3u;source_count[subset]++;
        for (uint c=0u;c<4u;c++) source_sum[4u*subset+c]+=pixels[4u*i+c];
    }
    for (uint subset=0u;subset<uint(state.subsets);subset++) for (uint c=0u;c<4u;c++) source_sum[4u*subset+c]=(source_sum[4u*subset+c]+source_count[subset]/2u)/source_count[subset];
    uint distance[3];for (uint i=0u;i<3u;i++) distance[i]=0u;
    for (uint a=0u;a<uint(state.subsets);a++) for (uint b=a+1u;b<uint(state.subsets);b++) for (uint c=0u;c<4u;c++) {
        int delta=int(source_sum[4u*a+c])-int(source_sum[4u*b+c]);distance[a==0u?b-1u:2u]+=uint(delta*delta)*(c==3u?8u:1u);
    }
    uint proxy[6];
    for (uint candidate=0u;candidate<6u;candidate++) {
        uint index=(uint(state.subsets)-2u)*768u+uint(state.part)*12u+candidate*2u,mask=partitions_extra[index+1u];proxy[candidate]=0u;
        for (uint part=0u;part<uint(state.subsets);part++) {
            uint population[3];for (uint i=0u;i<3u;i++) population[i]=0u;
            for (uint i=0u;i<16u;i++) if (((mask>>(2u*i))&3u)==part) population[(state.partitions>>(2u*i))&3u]++;
            uint count=population[0]+population[1]+population[2];
            proxy[candidate]+=(distance[0]*population[0]*population[1]+distance[1]*population[0]*population[2]+distance[2]*population[1]*population[2])/count;
        }
    }
    for (uint i=0u;i<uint(QASTC_EXTRA_PARTITIONS);i++) for (uint j=i+1u;j<6u;j++) if (proxy[selected_extra[j]]<proxy[selected_extra[i]]) {
        uint temporary=selected_extra[i];selected_extra[i]=selected_extra[j];selected_extra[j]=temporary;
    }
#endif
#if defined(QASTC_KEEP_EXTRA_LOOP) && !defined(__cplusplus)
    [[dont_unroll]]
#endif
    for (uint candidate=0u;candidate<uint(QASTC_EXTRA_PARTITIONS);candidate++) {
        uint index=(uint(state.subsets)-2u)*768u+uint(state.part)*12u+selected_extra[candidate]*2u;
        AstcBlock block=structure_partitioned(pixels,state,uint(state.subsets),partitions_extra[index],partitions_extra[index+1u],alpha,false,score);
        if (score<best_score) {best_score=score;best=block;}
    }
}
#endif

AstcBlock quasar_astc_bc7_structure(QASTC_ARRAY(uint,pixels,64),quasar_bc7_state state)
{
#ifdef QASTC_RECORD_SCORE
    final_block_score=0u;
#endif
    if (!state.valid) return astc_encode_ldr_box(pixels,4u);
    uint score;AstcBlock best;
    if (state.subsets==1) {
        best=structure_single(pixels,state,false,score);
        if (state.secondary>0) {
            uint error;AstcBlock candidate=structure_single(pixels,state,true,error);
            if (error<score) best=candidate;
        }
        return best;
    }
    uint best_score=0xffffffffu;bool alpha=false;
    for (uint i=0u;i<16u;i++) alpha=alpha||pixels[4u*i+3u]!=255u;
    for (uint candidate=0u;candidate<2u;candidate++) {
        uint seed,mask;
        if (state.subsets==3) {seed=partitions3[4u*uint(state.part)+2u*candidate];mask=partitions3[4u*uint(state.part)+2u*candidate+1u];}
        else {
            uint pattern=astc_bc7_partitions[2u*uint(state.part)+candidate];seed=pattern&1023u;mask=0u;
            for (uint i=0u;i<16u;i++) mask|=((pattern>>(10u+i))&1u)<<(2u*i);
        }
        AstcBlock block=structure_partitioned(pixels,state,uint(state.subsets),seed,mask,alpha,false,score);
        if (score<best_score) {best_score=score;best=block;}
    }
#ifdef QASTC_ROUND2
    if (best_score<16384u) {
#ifdef QASTC_RECORD_SCORE
        final_block_score=best_score;
#endif
        return best;
    }
#if defined(QASTC_EXTRA_PARTITIONS) && !defined(QASTC_EXTRA_LATE)
    structure_extra(pixels,state,alpha,best,best_score);
#endif
    if (state.subsets==2&&!alpha) for (uint candidate=0u;candidate<2u;candidate++) {
        uint pattern=astc_bc7_partitions[2u*uint(state.part)+candidate],seed=pattern&1023u,mask=0u;
        for (uint i=0u;i<16u;i++) mask|=((pattern>>(10u+i))&1u)<<(2u*i);
        AstcBlock block=structure_partitioned(pixels,state,2u,seed,mask,false,true,score);
        if (score<best_score) {best_score=score;best=block;}
    }
    for (uint candidate=0u;candidate<2u;candidate++) {
        quasar_bc7_state fitted=state;fitted.subsets=1;fitted.rotation=0;fitted.secondary=alpha?2:0;
        uint first=0u,second=0u;
        for (uint pass=0u;pass<2u;pass++) {
            uint maximum=0u;
            for (uint i=0u;i<16u;i++) {
                uint distance=0u;
                for (uint c=0u;c<3u;c++) {int d=int(pixels[4u*i+c])-int(pixels[4u*first+c]);distance+=uint(d*d);}
                if (distance>maximum) {maximum=distance;second=i;}
            }
            if (pass==0u) first=second;
        }
        fitted.endpoints[0]=0u;fitted.endpoints[1]=0u;
        for (uint c=0u;c<4u;c++) {
            uint a=pixels[4u*first+c],b=pixels[4u*second+c],lo=255u,hi=0u;
            for (uint i=0u;i<16u;i++) {uint v=pixels[4u*i+c];lo=v<lo?v:lo;hi=v>hi?v:hi;}
            if (candidate==1u||c==3u) {bool ascending=a<=b;a=ascending?lo:hi;b=ascending?hi:lo;}
            fitted.endpoints[0]|=a<<(8u*c);fitted.endpoints[1]|=b<<(8u*c);
        }
        AstcBlock block=structure_single(pixels,fitted,alpha,score);
        if (score<best_score) {best_score=score;best=block;}
#ifdef QASTC_ALPHA5
        if (alpha) {
            block=structure_single5(pixels,fitted,score);
            if (score<best_score) {best_score=score;best=block;}
        }
#endif
    }
#if defined(QASTC_EXTRA_PARTITIONS) && defined(QASTC_EXTRA_LATE)
    if (best_score>=QASTC_EXTRA_THRESHOLD) structure_extra(pixels,state,alpha,best,best_score);
#endif
#endif
#ifdef QASTC_RECORD_SCORE
    final_block_score=best_score;
#endif
    return best;
}
#undef QASTC_TABLE
#undef QASTC_END
#undef QASTC_ARRAY
#undef QASTC_OUT
#undef QASTC_REF
#endif
