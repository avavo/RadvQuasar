/* SPDX-License-Identifier: MIT */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d12.h>
#include <stdio.h>

typedef HRESULT (WINAPI *create_device_fn)(IUnknown *, D3D_FEATURE_LEVEL, REFIID, void **);
static const GUID device_iid = {0x189819f1,0x1db6,0x4b57,{0xbe,0x54,0x18,0x21,0x33,0x9b,0x85,0xf7}};

int main(int argc, char **argv)
{
    char configured[MAX_PATH]={0};
    GetEnvironmentVariableA("QUASAR_D3D_CAP_LOG",configured,sizeof(configured));
    FILE *log = fopen(argc > 1 ? argv[1] : configured[0]?configured:"D:\\quasar-re4-caps.txt", "w");
    if (!log) return 2;
    HMODULE dll = LoadLibraryA("d3d12.dll");
    char path[MAX_PATH] = {0};
    if (dll) GetModuleFileNameA(dll,path,sizeof(path));
    fprintf(log,"module=%s load_error=%lu\n",path,(unsigned long)GetLastError());
    union {FARPROC symbol;create_device_fn create;} entry;
    entry.symbol=dll?GetProcAddress(dll,"D3D12CreateDevice"):NULL;
    create_device_fn create=entry.create;
    if (!create) {fclose(log);return 3;}
    ID3D12Device *device = NULL;
    HRESULT hr = create(NULL,D3D_FEATURE_LEVEL_11_0,&device_iid,(void **)&device);
    fprintf(log,"create_device=0x%08lx\n",(unsigned long)hr);
    if (FAILED(hr)) {fclose(log);return 4;}
    D3D12_FEATURE_DATA_D3D12_OPTIONS options = {0};
    hr=ID3D12Device_CheckFeatureSupport(device,D3D12_FEATURE_D3D12_OPTIONS,&options,sizeof(options));
    fprintf(log,"options hr=%08lx binding=%u tiled=%u logic=%u rovs=%u conservative=%u precision=%u\n",(unsigned long)hr,options.ResourceBindingTier,options.TiledResourcesTier,options.OutputMergerLogicOp,options.ROVsSupported,options.ConservativeRasterizationTier,options.MinPrecisionSupport);
    D3D12_FEATURE_DATA_D3D12_OPTIONS1 one = {0};
    hr=ID3D12Device_CheckFeatureSupport(device,D3D12_FEATURE_D3D12_OPTIONS1,&one,sizeof(one));
    fprintf(log,"options1 hr=%08lx wave=%u min=%u max=%u int64=%u expanded_compute=%u\n",(unsigned long)hr,one.WaveOps,one.WaveLaneCountMin,one.WaveLaneCountMax,one.Int64ShaderOps,one.ExpandedComputeResourceStates);
    D3D12_FEATURE_DATA_D3D12_OPTIONS5 five = {0};
    hr=ID3D12Device_CheckFeatureSupport(device,D3D12_FEATURE_D3D12_OPTIONS5,&five,sizeof(five));
    fprintf(log,"options5 hr=%08lx raytracing=%u renderpass=%u\n",(unsigned long)hr,five.RaytracingTier,five.RenderPassesTier);
    unsigned models[]={0x60,0x61,0x62,0x63,0x64,0x65,0x66,0x67};
    for (unsigned i=0;i<sizeof(models)/sizeof(models[0]);i++) {
        D3D12_FEATURE_DATA_SHADER_MODEL model={(D3D_SHADER_MODEL)models[i]};
        hr=ID3D12Device_CheckFeatureSupport(device,D3D12_FEATURE_SHADER_MODEL,&model,sizeof(model));
        fprintf(log,"shader_model requested=%02x hr=%08lx returned=%02x\n",models[i],(unsigned long)hr,model.HighestShaderModel);
    }
    D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_0,D3D_FEATURE_LEVEL_12_0,D3D_FEATURE_LEVEL_12_1,(D3D_FEATURE_LEVEL)0xc200};
    D3D12_FEATURE_DATA_FEATURE_LEVELS level={4,levels,0};
    hr=ID3D12Device_CheckFeatureSupport(device,D3D12_FEATURE_FEATURE_LEVELS,&level,sizeof(level));
    fprintf(log,"feature_level hr=%08lx maximum=%04x\n",(unsigned long)hr,level.MaxSupportedFeatureLevel);
    DXGI_FORMAT formats[]={DXGI_FORMAT_BC4_UNORM,DXGI_FORMAT_BC5_UNORM,DXGI_FORMAT_BC6H_UF16,DXGI_FORMAT_BC7_UNORM,DXGI_FORMAT_BC7_UNORM_SRGB,DXGI_FORMAT_R11G11B10_FLOAT,DXGI_FORMAT_R10G10B10A2_UNORM};
    for (unsigned i=0;i<sizeof(formats)/sizeof(formats[0]);i++) {
        D3D12_FEATURE_DATA_FORMAT_SUPPORT format={formats[i],0,0};
        hr=ID3D12Device_CheckFeatureSupport(device,D3D12_FEATURE_FORMAT_SUPPORT,&format,sizeof(format));
        fprintf(log,"format=%u hr=%08lx support1=%08x support2=%08x\n",formats[i],(unsigned long)hr,format.Support1,format.Support2);
    }
    ID3D12Device_Release(device);
    fprintf(log,"probe=COMPLETE\n");fclose(log);return 0;
}
