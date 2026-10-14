#include "../third_party/powervr-pvrtc/PVRTDecompress.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#include <sys/stat.h>

static unsigned checks,errors;
static uint32_t u32(const uint8_t *p) {uint32_t v;std::memcpy(&v,p,4);return v;}
static void put32(uint8_t *p,uint32_t v) {std::memcpy(p,&v,4);}
static bool power2(uint32_t v) {return v && !(v&(v-1));}
static size_t compressed_size(uint32_t w,uint32_t h,unsigned bpp)
{
    return size_t(std::max(w,bpp==2?16u:8u))*std::max(h,8u)*bpp/8;
}
static void check(const char *name,bool pass)
{
    ++checks;errors+=!pass;std::printf("PVRTC test=%s result=%s\n",name,pass?"PASS":"FAIL");
}
struct Mip {uint32_t w,h;std::vector<uint8_t> rgba;};
struct Texture {unsigned pixel_format,color_space;std::vector<Mip> mips;};

static bool decode(const std::vector<uint8_t> &file,Texture &out,std::string &reason)
{
    if(file.size()<52 || u32(file.data())!=0x03525650) {reason="PVR v3 header required";return false;}
    unsigned pixel=u32(file.data()+8),colors=u32(file.data()+16);
    if(u32(file.data()+12) || pixel>3) {reason="Only PVRTC1 RGB/RGBA 2bpp/4bpp; PVRTC2 is not implemented";return false;}
    if(u32(file.data()+4) || colors>1 || u32(file.data()+20)) {reason="Only straight alpha UNORM8 linear/sRGB textures";return false;}
    uint32_t w=u32(file.data()+28),h=u32(file.data()+24),mips=u32(file.data()+44);
    if(!power2(w)||!power2(h)||w>8192||h>8192||u32(file.data()+32)!=1||u32(file.data()+36)!=1||u32(file.data()+40)!=1) {
        reason="Only power-of-two 2D textures up to 8192 with one surface and one face";return false;
    }
    unsigned maximum=1;for(uint32_t dim=std::max(w,h);dim>1;dim>>=1)++maximum;
    if(!mips||mips>maximum) {reason="Invalid mip count";return false;}
    size_t offset=52ull+u32(file.data()+48);unsigned bpp=pixel<2?2:4;
    if(offset>file.size()){reason="Truncated metadata";return false;}
    size_t cursor=offset;
    for(unsigned mip=0;mip<mips;++mip) {
        size_t size=compressed_size(std::max(1u,w>>mip),std::max(1u,h>>mip),bpp);
        if(size>file.size()-cursor) {reason="Truncated PVRTC mip data";return false;}
        cursor+=size;
    }
    if(cursor!=file.size()) {reason="Unexpected trailing data";return false;}
    out={pixel,colors,{}};
    for(unsigned mip=0;mip<mips;++mip) {
        uint32_t mw=std::max(1u,w>>mip),mh=std::max(1u,h>>mip);
        std::vector<uint64_t> aligned(compressed_size(mw,mh,bpp)/8);
        std::memcpy(aligned.data(),file.data()+offset,aligned.size()*8);
        Mip decoded={mw,mh,std::vector<uint8_t>(size_t(mw)*mh*4)};
        pvr::PVRTDecompressPVRTC(aligned.data(),bpp==2,mw,mh,decoded.rgba.data());
        if(!(pixel&1))for(size_t i=3;i<decoded.rgba.size();i+=4)decoded.rgba[i]=255;
        offset+=aligned.size()*8;out.mips.push_back(std::move(decoded));
    }
    return true;
}

static bool save(const Texture &texture,const std::string &directory)
{
    if(mkdir(directory.c_str(),0700)) {std::printf("FAIL choose a new output directory\n");return false;}
    std::string json="{\n  \"codec\":\"PVRTC1 software decode\",\n  \"driver_fallback\":false,\n  \"pixel_format\":"+
        std::to_string(texture.pixel_format)+",\n  \"color_space\":\""+(texture.color_space?std::string("sRGB"):std::string("linear"))+
        "\",\n  \"upload_format\":\""+(texture.color_space?std::string("R8G8B8A8_SRGB"):std::string("R8G8B8A8_UNORM"))+"\",\n  \"mips\":[\n";
    for(unsigned i=0;i<texture.mips.size();++i) {
        const Mip &mip=texture.mips[i];char name[64];std::snprintf(name,sizeof(name),"mip%02u.rgba",i);
        std::ofstream output(directory+"/"+name,std::ios::binary);output.write(reinterpret_cast<const char *>(mip.rgba.data()),mip.rgba.size());
        if(!output)return false;
        if(i)json+=",\n";
        json+="    {\"file\":\""+std::string(name)+"\",\"width\":"+std::to_string(mip.w)+",\"height\":"+std::to_string(mip.h)+",\"bytes\":"+std::to_string(mip.rgba.size())+"}";
    }
    json+="\n  ]\n}\n";std::ofstream manifest(directory+"/texture.json");manifest<<json;return bool(manifest);
}

static std::vector<uint8_t> fixture(unsigned pixel,uint32_t w,uint32_t h,unsigned mips,uint32_t color,unsigned space,bool random)
{
    std::vector<uint8_t> file(52);put32(file.data(),0x03525650);put32(file.data()+8,pixel);put32(file.data()+16,space);
    put32(file.data()+24,h);put32(file.data()+28,w);put32(file.data()+32,1);put32(file.data()+36,1);put32(file.data()+40,1);put32(file.data()+44,mips);
    uint32_t state=0x24681357;
    for(unsigned mip=0;mip<mips;++mip) {
        size_t old=file.size(),size=compressed_size(std::max(1u,w>>mip),std::max(1u,h>>mip),pixel<2?2:4);file.resize(old+size);
        for(size_t i=old;i<file.size();i+=8) {
            state^=state<<13;state^=state>>17;state^=state<<5;put32(file.data()+i,random?state:0);
            state^=state<<13;state^=state>>17;state^=state<<5;put32(file.data()+i+4,random?state:color);
        }
    }
    return file;
}

static int self_test(const std::string &directory)
{
    if(mkdir(directory.c_str(),0700))return 2;
    const uint32_t colors[]={0xfc00fc00,0x83e083e0,0x801f801e,0xfffffffe,0};
    const uint8_t rgba[][4]={{255,0,0,255},{0,255,0,255},{0,0,255,255},{255,255,255,255},{0,0,0,0}};
    unsigned id=0;
    for(unsigned pixel=0;pixel<4;++pixel)for(unsigned c=0;c<5;++c) {
        Texture texture;std::string reason;
        auto bytes=fixture(pixel,32,16,6,colors[c],c%2,false);bool ok=decode(bytes,texture,reason);
        if(ok)for(const auto &mip:texture.mips)for(size_t i=0;i<mip.rgba.size();++i) {
            uint8_t want=i%4==3 && !(pixel&1)?255:rgba[c][i%4];ok&=mip.rgba[i]==want;
        }
        check("known-color-mips-alpha",ok);
        if(ok) {char name[64];std::snprintf(name,sizeof(name),"case%02u",id++);if(!save(texture,directory+"/"+name))return 2;}
    }
    for(unsigned pixel=0;pixel<4;++pixel)for(unsigned space=0;space<2;++space) {
        Texture t;std::string reason;auto bytes=fixture(pixel,64,32,7,0,space,true);bool ok=decode(bytes,t,reason);
        check("random-modulation-decode",ok);
        if(ok){char name[64];std::snprintf(name,sizeof(name),"case%02u",id++);if(!save(t,directory+"/"+name))return 2;}
    }
    auto valid=fixture(1,16,8,1,colors[0],0,false);
    for(unsigned variant=0;variant<8;++variant) {
        auto bad=valid;switch(variant) {
        case 0:bad.resize(51);break;case 1:bad.pop_back();break;case 2:put32(bad.data()+8,4);break;
        case 3:put32(bad.data()+28,17);break;case 4:put32(bad.data()+40,6);break;
        case 5:put32(bad.data()+44,0);break;case 6:put32(bad.data()+48,0xffffffff);break;case 7:bad.push_back(0);break;
        }
        Texture t;std::string reason;check("reject-unsupported-or-truncated",!decode(bad,t,reason));
    }
    std::printf("pvrtc_decode=%s checks=%u errors=%u gpu_fixtures=%u\n",errors?"FAIL":"PASS",checks,errors,id);return errors?1:0;
}

static int benchmark()
{
    for(unsigned pixel:{1u,3u}) {
        auto file=fixture(pixel,1024,1024,1,0,0,true);std::vector<double> times;Texture out;std::string reason;
        for(unsigned i=0;i<12;++i) {
            auto start=std::chrono::steady_clock::now();bool ok=decode(file,out,reason);
            auto end=std::chrono::steady_clock::now();if(!ok)return 1;
            if(i>=2)times.push_back(std::chrono::duration<double,std::milli>(end-start).count());
        }
        std::sort(times.begin(),times.end());std::printf("PVRTC benchmark=1024x1024 pixel=%u iterations=10 median_ms=%.3f max_ms=%.3f input_bytes=%zu rgba_bytes=%zu\n",
            pixel,times[times.size()/2],times.back(),file.size()-52,out.mips[0].rgba.size());
    }
    return 0;
}

int main(int argc,char **argv)
{
    std::setvbuf(stdout,nullptr,_IONBF,0);
    if(argc==3 && std::string(argv[1])=="--self-test")return self_test(argv[2]);
    if(argc==2 && std::string(argv[1])=="--benchmark")return benchmark();
    if(argc!=3)return 2;
    std::ifstream input(argv[1],std::ios::binary|std::ios::ate);if(!input)return 2;
    auto length=input.tellg();if(length<0 || length>256*1024*1024)return 2;
    std::vector<uint8_t> file(static_cast<size_t>(length));input.seekg(0);input.read(reinterpret_cast<char *>(file.data()),file.size());if(!input)return 2;
    Texture texture;std::string reason;
    if(!decode(file,texture,reason)){std::printf("FAIL %s\n",reason.c_str());return 1;}
    if(!save(texture,argv[2]))return 2;
    std::printf("pvrtc_conversion=PASS mips=%zu driver_fallback=0\n",texture.mips.size());return 0;
}
