"""Compare actual PM4/NGG functions and the DCC-MSAA gate with the pinned prior source."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--baseline-ref',required=True)
p.add_argument('--zig',type=Path,required=True)
p.add_argument('--mesa-build',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
a=p.parse_args()
root=Path(__file__).resolve().parents[2]
a.output.mkdir(parents=True,exist_ok=False)
baseline=subprocess.check_output(['git','rev-parse',a.baseline_ref+'^{commit}'],cwd=root,text=True).strip()
inputs={}
def read(name,prior=False):
    data=(subprocess.check_output(['git','show',baseline+':'+name],cwd=root) if prior else (root/name).read_bytes()).replace(b'\r\n',b'\n')
    inputs[('baseline/' if prior else '')+name]=hashlib.sha256(data).hexdigest()
    return data.decode()
def function(text,signature):
    start=text.index(signature)
    end=text.index('{',start)+1
    depth=1
    while depth:
        depth+=(text[end]=='{')-(text[end]=='}')
        end+=1
    return text[start:end]

source=r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "amd_family.h"
#include "sid.h"
#include "compiler/shader_enums.h"
#include "quasar_gpu_policy.h"
#include "quasar_register_policy.h"
#include "quasar_register_map.h"
struct trace { uint32_t words[32]; unsigned count; };
static struct trace trace;
static void emit(uint32_t value) { assert(trace.count<32); trace.words[trace.count++]=value; }
struct ac_pm4_state { bool pairs, privileged; };
static bool ac_mgfx2_regmap_active, premap;
static bool ac_mgfx2_preamble_remap(void) { emit(1); return premap; }
static uint32_t ac_mgfx2_remap_dw(uint32_t base,uint32_t offset) {
   emit(2);emit(base);emit(offset);
   return quasar_register_translate(base==SI_CONTEXT_REG_OFFSET?QUASAR_REGISTER_CONTEXT:QUASAR_REGISTER_SHADER,offset);
}
static bool is_privileged_reg(struct ac_pm4_state *state,unsigned reg) {
   emit(3);emit(reg);return state->privileged && reg>=SI_CONFIG_REG_OFFSET && reg<SI_CONFIG_REG_END;
}
static void ac_pm4_set_privileged_reg(struct ac_pm4_state *state,unsigned reg,uint32_t value) {
   (void)state;emit(4);emit(reg);emit(value);
}
static unsigned regular_opcode_to_pairs(struct ac_pm4_state *state,unsigned opcode) {
   emit(5);emit(opcode);return opcode+(state->pairs?256:0);
}
static void ac_pm4_set_reg_custom(struct ac_pm4_state *state,unsigned reg,uint32_t value,unsigned opcode,unsigned index) {
   (void)state;emit(6);emit(reg);emit(value);emit(opcode);emit(index);
}
#define fprintf(...) ((void)0)
struct gpu { unsigned gfx_level; };
struct radv_compiler_info { struct gpu *ac; struct { bool gfx11_ge; } hw; struct { bool use_ngg,no_ngg_gs; } key; };
struct fake_nir { struct { struct { unsigned invocations,vertices_out; } gs; unsigned min_subgroup_size,max_subgroup_size; } info; void *xfb_info; };
struct radv_shader_stage { struct fake_nir *nir; struct { mesa_shader_stage stage,next_stage; bool is_ngg; } info; };
typedef uint32_t VkShaderStageFlagBits;
#define TEST_STAGE_COUNT MESA_SHADER_MESH_STAGES
_Static_assert(TEST_STAGE_COUNT>MESA_SHADER_MESH,"mesh stage must fit the fixture");
#define radv_foreach_stage(i,mask) for (unsigned i=0;i<TEST_STAGE_COUNT;i++) if ((mask)&(1u<<i))
struct image { struct { unsigned samples; } vk; };
struct pdev { struct gpu info; bool use_fmask; };
'''
source+=function(read('mesa/src/amd/vulkan/radv_shader.h'),'static inline bool\nradv_is_last_vgt_stage(')+'\n'
for prior,label in [(True,'prior'),(False,'current')]:
    text=read('mesa/src/amd/common/ac_pm4.c',prior)
    source+=function(text,'void ac_pm4_set_reg(').replace('ac_pm4_set_reg(',label+'_pm4(',1)+'\n'
    text=read('mesa/src/amd/vulkan/radv_pipeline_graphics.c',prior)
    source+=function(text,'static void\nradv_fill_shader_info_ngg(').replace('radv_fill_shader_info_ngg(',label+'_ngg(',1)+'\n'
    text=read('mesa/src/amd/vulkan/radv_image.c',prior)
    marker=('   if (image->vk.samples > 1 && pdev->info.gfx_level < GFX11 && !pdev->use_fmask)' if prior else
            '   if (!quasar_gpu_dcc_msaa_supported(')
    start=text.index(marker)
    gate=text[start:text.index('   return radv_are_formats_dcc_compatible',start)]
    source+=f'static bool {label}_dcc(struct image *image, struct pdev *pdev) {{\n'+gate+'return true; }\n'
source+=r'''
static unsigned pm4_cases;
static void check_pm4(unsigned reg,unsigned flags) {
   struct ac_pm4_state state={(flags&4)!=0,(flags&8)!=0};
   ac_mgfx2_regmap_active=(flags&1)!=0;premap=(flags&2)!=0;
   uint32_t value=reg*1664525u+1013904223u;
   memset(&trace,0,sizeof(trace));prior_pm4(&state,reg,value);struct trace expected=trace;
   memset(&trace,0,sizeof(trace));current_pm4(&state,reg,value);
   assert(memcmp(&trace,&expected,sizeof(trace))==0);pm4_cases++;
}
int main(void) {
   for (unsigned reg=0;reg<=CIK_UCONFIG_REG_END;reg+=4)
      for (unsigned flags=0;flags<16;flags++) check_pm4(reg,flags);
   const unsigned edges[]={SI_CONFIG_REG_OFFSET,SI_CONFIG_REG_END,SI_SH_REG_END,
      SI_CONTEXT_REG_OFFSET,SI_CONTEXT_REG_END,CIK_UCONFIG_REG_END,0xffffffffu};
   for (unsigned i=0;i<ARRAY_SIZE(edges);i++)
      for (unsigned shift=0;shift<4;shift++)
         for (unsigned flags=0;flags<16;flags++) check_pm4(edges[i]+shift-1u,flags);
   unsigned ngg_cases=0,dcc_cases=0;
   const unsigned stage_ids[]={MESA_SHADER_VERTEX,MESA_SHADER_TESS_EVAL,MESA_SHADER_GEOMETRY,MESA_SHADER_MESH};
   const mesa_shader_stage next[]={MESA_SHADER_TESS_CTRL,MESA_SHADER_GEOMETRY,MESA_SHADER_FRAGMENT,MESA_SHADER_NONE};
   const unsigned invocations[]={1,1,1,4,4,32}, vertices[]={32,256,257,64,65,32};
   for (unsigned level=0;level<=GFX12_1+1;level++)
   for (unsigned flags=0;flags<8;flags++)
   for (unsigned present=0;present<16;present++)
   for (unsigned variant=0;variant<256;variant++)
   for (unsigned edge=0;edge<6;edge++) {
      struct gpu gpu={level};
      struct radv_compiler_info compiler={&gpu,{(flags&1)!=0},{(flags&2)!=0,(flags&4)!=0}};
      struct fake_nir old_nir[TEST_STAGE_COUNT]={0},new_nir[TEST_STAGE_COUNT]={0};
      struct radv_shader_stage old[TEST_STAGE_COUNT]={0},current[TEST_STAGE_COUNT]={0};
      unsigned active=0;
      for (unsigned i=0;i<4;i++) {
         unsigned s=stage_ids[i];
         old[s].info.stage=current[s].info.stage=s;
         old[s].info.next_stage=current[s].info.next_stage=next[(variant>>(2*i))&3];
         old[s].info.is_ngg=current[s].info.is_ngg=(variant&(1u<<i))!=0;
         old_nir[s].info.gs.invocations=new_nir[s].info.gs.invocations=invocations[edge];
         old_nir[s].info.gs.vertices_out=new_nir[s].info.gs.vertices_out=vertices[edge];
         old_nir[s].info.min_subgroup_size=new_nir[s].info.min_subgroup_size=32;
         old_nir[s].info.max_subgroup_size=new_nir[s].info.max_subgroup_size=64;
         if (variant&(16u<<i)) old_nir[s].xfb_info=new_nir[s].xfb_info=(void*)1;
         if (present&(1u<<i)) {old[s].nir=&old_nir[s];current[s].nir=&new_nir[s];active|=1u<<s;}
      }
      prior_ngg(&compiler,old,active);current_ngg(&compiler,current,active);
      for (unsigned s=0;s<TEST_STAGE_COUNT;s++) {
         assert(old[s].info.stage==current[s].info.stage);
         assert(old[s].info.next_stage==current[s].info.next_stage);
         assert(old[s].info.is_ngg==current[s].info.is_ngg);
         if (old_nir[s].info.gs.invocations!=new_nir[s].info.gs.invocations ||
             old_nir[s].info.gs.vertices_out!=new_nir[s].info.gs.vertices_out ||
             old_nir[s].info.min_subgroup_size!=new_nir[s].info.min_subgroup_size ||
             old_nir[s].info.max_subgroup_size!=new_nir[s].info.max_subgroup_size ||
             old_nir[s].xfb_info!=new_nir[s].xfb_info) {
            printf("FAIL level=%u flags=%u present=%u variant=%u edge=%u stage=%u old=%u/%u/%u/%u new=%u/%u/%u/%u\n",
               level,flags,present,variant,edge,s,
               old_nir[s].info.gs.invocations,old_nir[s].info.gs.vertices_out,
               old_nir[s].info.min_subgroup_size,old_nir[s].info.max_subgroup_size,
               new_nir[s].info.gs.invocations,new_nir[s].info.gs.vertices_out,
               new_nir[s].info.min_subgroup_size,new_nir[s].info.max_subgroup_size);
            return 1;
         }
      }
      ngg_cases++;
   }
   const unsigned samples[]={0,1,2,4,8,16,32,64,0x80000000u,0xffffffffu};
   for (unsigned level=0;level<=GFX12_1+1;level++)
   for (unsigned i=0;i<ARRAY_SIZE(samples);i++)
   for (unsigned fmask=0;fmask<2;fmask++) {
      struct image image={{samples[i]}};struct pdev device={{level},fmask!=0};
      assert(prior_dcc(&image,&device)==current_dcc(&image,&device));dcc_cases++;
   }
   printf("PASS pm4=%u ngg=%u dcc_msaa=%u\n",pm4_cases,ngg_cases,dcc_cases);
}
'''
source_path=a.output/'contract.c'
source_path.write_text(source,encoding='utf-8',newline='\n')
binary=a.output.resolve()/'contract.exe'
command=[str(a.zig),'cc','-std=c11','-O2','-UNDEBUG','-Wall','-Wextra','-Werror',
         '-DHAVE_STRUCT_TIMESPEC','-DHAVE_FUNC_ATTRIBUTE_UNUSED',
         '-I'+str(root/'quasar/include'),'-I'+str(root/'mesa/src'),'-I'+str(root/'mesa/include'),
         '-I'+str(root/'mesa/src/amd/common'),'-I'+str(a.mesa_build/'src/amd/common'),str(source_path),'-o',str(binary)]
build=subprocess.run(command,capture_output=True,text=True)
(a.output/'build.log').write_text(build.stdout+build.stderr,encoding='utf-8')
if build.returncode:raise RuntimeError(build.stderr)
run=subprocess.run([str(binary)],capture_output=True,text=True)
(a.output/'run.log').write_text(run.stdout+run.stderr,encoding='utf-8')
if run.returncode or not run.stdout.startswith('PASS '):raise RuntimeError(run.stdout+run.stderr)
guards={
 'mesa/src/amd/vulkan/radv_cmd_buffer.c':(5,2),
 'mesa/src/amd/vulkan/radv_query.c':(1,0),
 'mesa/src/amd/vulkan/radv_queue.c':(1,0),
 'mesa/src/amd/vulkan/radv_pipeline_graphics.c':(1,0),
 'mesa/src/amd/vulkan/radv_shader_args.c':(1,0)}
for name,(positive,negative) in guards.items():
    old=read(name,True);current=read(name)
    assert current.count('quasar_gpu_uses_modern_geometry(')-old.count('quasar_gpu_uses_modern_geometry(')==positive+negative,name
    assert current.count('!quasar_gpu_uses_modern_geometry(')-old.count('!quasar_gpu_uses_modern_geometry(')==negative,name
for name in ['quasar/include/quasar_gpu_policy.h','quasar/include/quasar_register_policy.h',
    'quasar/include/quasar_register_map.h','mesa/src/amd/common/sid.h','mesa/src/compiler/shader_enums.h',
    'quasar/scripts/test-port-contract-r9.py']:read(name)
result={'status':'PASS','baseline_commit':baseline,'result':run.stdout.strip(),
    'method':'Full actual PM4 register setter and full NGG state-selection function with traced/stubbed dependencies; actual DCC gate; real AMD/shader enums and register map.',
    'geometry_call_sites':11,'gpu_tested':False,'input_lf_sha256':inputs,
    'generated_source_sha256':hashlib.sha256(source_path.read_bytes()).hexdigest(),
    'executable_sha256':hashlib.sha256(binary.read_bytes()).hexdigest()}
(a.output/'summary.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8',newline='\n')
print(run.stdout.strip())
