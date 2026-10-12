"""Host controls using the actual binning/cache-flush functions from Mesa.

The output sink records events/register writes; no GPU is opened. This checks
state restoration and event ordering, not device-specific completion semantics.
"""
import argparse
from pathlib import Path
import re
import subprocess

p = argparse.ArgumentParser()
p.add_argument('--mesa', type=Path, required=True)
p.add_argument('--mesa-build', type=Path, required=True)
p.add_argument('--zig', type=Path, required=True)
p.add_argument('--out', type=Path, required=True)
a = p.parse_args()
a.out.mkdir(parents=True, exist_ok=True)

def function(text, name):
    pos = text.index('\n'+name+'(')
    start = text.rfind('\nstatic ',0,pos)+1
    left = text.index('{',pos)
    depth = 1
    right = left+1
    while depth:
        depth += (text[right]=='{')-(text[right]=='}')
        right += 1
    return text[start:right]

def enum(text, name):
    start = text.index('enum '+name+' {')
    return text[start:text.index('};', start)+2]

cmd = (a.mesa/'src/amd/vulkan/radv_cmd_buffer.c').read_text()
cs = (a.mesa/'src/amd/vulkan/radv_cs.c').read_text()
h = (a.mesa/'src/amd/vulkan/radv_cmd_buffer.h').read_text()
macros = (a.mesa/'src/amd/common/ac_cmdbuf.h').read_text()
macro_start = macros.index('#define ac_cmdbuf_opt_set_ctx_reg(')
macro_end = macros.index('\n#define ',macro_start+1)
binning = function(cmd,'radv_emit_binning_state')
flush = function(cs,'gfx10_cs_emit_cache_flush')
rgp = sorted(set(re.findall(r'AC_RGP_FLUSH_\w+',flush)))
text = r'''
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include "sid.h"
enum amd_gfx_level {GFX7=7,GFX9=9,GFX10=10,GFX10_3=103,GFX11=110,GFX12=120};
enum { AMD_IP_GFX, AMD_IP_COMPUTE, AC_XCLIPSE_940=940,
       AC_TRACKED_PA_SC_CONSERVATIVE_RASTERIZATION_CNTL=0,
       AC_TRACKED_PA_SC_BINNER_CNTL_0=1, RADV_CMD_DIRTY_MSAA_STATE=1 };
struct tracked { uint32_t reg_saved_mask[1]; uint32_t reg_value[2]; };
struct radv_cmd_stream { void *b; int hw_ip; struct tracked tracked_regs; bool context_roll; };
struct radv_physical_device { struct {enum amd_gfx_level gfx_level; int xclipse_model;} info; };
struct radv_device { struct radv_physical_device *pdev; };
struct radv_cmd_buffer { struct radv_cmd_stream *cs; struct {unsigned dirty;} state; struct radv_device *device; };
static struct radv_device *radv_cmd_buffer_device(struct radv_cmd_buffer *c) {return c->device;}
static struct radv_physical_device *radv_device_physical(struct radv_device *d) {return d->pdev;}
static uint32_t radv_get_binning_state(struct radv_cmd_buffer *c) {return 123;}
static uint32_t radv_get_disabled_binning_state(struct radv_cmd_buffer *c) {return 456;}
static bool xclipse_binning_disabled_test(void) {return false;}
static unsigned data[256], n, releases, last_event, current_reg, last_reg, last_value;
static void emit(unsigned x) { assert(n<256); data[n++]=x; }
static void reg_write(unsigned reg,unsigned value) {last_reg=reg; last_value=value;emit(value);}
#define BITSET_TEST(a,i) (((a)[0]>>(i))&1)
#define BITSET_SET(a,i) ((a)[0]|=1u<<(i))
#define radeon_begin(cs) {struct radv_cmd_stream *__cs=(cs); struct tracked *__regs=&__cs->tracked_regs;
#define radeon_end() }
#define radeon_emit(x) emit(x)
#define radeon_set_context_reg_seq(reg,count) (current_reg=(reg))
#define radeon_set_context_reg(reg,value) reg_write(reg,value)
#define radeon_set_sh_reg(reg,value) reg_write(reg,value)
#define radeon_event_write(x) emit(x)
#define ac_cmdbuf_set_ctx_reg(reg,value) reg_write(reg,value)
#define radeon_opt_set_context_reg(reg,id,value) ac_cmdbuf_opt_set_ctx_reg(__regs,reg,id,value)
'''
text += enum(h,'radv_cmd_flush_bits')+'\n'+enum(h,'radv_pws_acquire_point')+'\n'
text += 'enum ac_rgp_flush_bits {'+','.join(f'{name}=1u<<{i}' for i,name in enumerate(rgp))+'};\n'
text += macros[macro_start:macro_end]+'\n'
text += r'''
static void ac_emit_cp_release_mem_pws(void *b,int gfx,int ip,unsigned event,unsigned gcr) {releases++;last_event=event;emit(event);}
static void ac_emit_cp_acquire_mem_pws(void *b,int gfx,int ip,unsigned event,unsigned stage,unsigned ctr,unsigned gcr) {}
static void ac_emit_cp_release_mem(void *b,int gfx,int ip,unsigned event,unsigned flags,unsigned dst,unsigned intr,unsigned sel,uint64_t va,unsigned val,uint64_t bug) {releases++;last_event=event;emit(event);}
static void ac_emit_cp_wait_mem(void *b,uint64_t va,unsigned v,unsigned mask,unsigned func) {}
static void ac_emit_cp_pfp_sync_me(void *b,bool x) {}
static void radv_cp_acquire_mem(struct radv_cmd_stream *c,enum amd_gfx_level gfx,unsigned gcr,unsigned engine,enum ac_rgp_flush_bits *rgp) {}
'''
text += binning+'\n'+flush+'\n'
text += r'''
int main(void) {
 struct radv_cmd_stream s={.hw_ip=AMD_IP_GFX};
 struct radv_physical_device p={.info={.gfx_level=GFX10_3,.xclipse_model=940}};
 struct radv_device d={.pdev=&p}; struct radv_cmd_buffer c={.cs=&s,.device=&d};
 unsigned wanted[]={0,0x100,0x03e00000,0x80000000};
 for(unsigned i=0;i<4;i++) {
   s.tracked_regs.reg_saved_mask[0]=1; s.tracked_regs.reg_value[0]=wanted[i];c.state.dirty=0;n=0;
   radv_emit_binning_state(&c);
   assert(n==3 && data[2]==0x03e00000);
   assert(s.tracked_regs.reg_value[0]==data[2]);
   assert(c.state.dirty & RADV_CMD_DIRTY_MSAA_STATE);
   /* The real tracked-register macro used by radv_emit_msaa_state. */
   radeon_begin(&s);
   radeon_opt_set_context_reg(R_028C4C_PA_SC_CONSERVATIVE_RASTERIZATION_CNTL,0,wanted[i]);
   radeon_end();
   assert(s.tracked_regs.reg_value[0]==wanted[i]);
   if(wanted[i]!=0x03e00000) assert(n==4 && last_reg==R_028C4C_PA_SC_CONSERVATIVE_RASTERIZATION_CNTL && last_value==wanted[i]);
 }
 enum ac_rgp_flush_bits rgp=0; uint32_t count=0;
 for(unsigned pws=0;pws<2;pws++) {
   enum radv_cmd_flush_bits f=RADV_CMD_FLAG_FLUSH_AND_INV_DB | RADV_CMD_FLAG_FLUSH_AND_INV_DB_META |
      RADV_CMD_FLAG_XCLIPSE_DB_FULL_FLUSH | RADV_CMD_FLAG_XCLIPSE_DRAIN_BEFORE_TS;
   if(pws) f|=RADV_CMD_FLAG_XCLIPSE_PWS;
   n=releases=0;
   gfx10_cs_emit_cache_flush(&s,GFX10_3,&count,4096,f,RADV_PWS_ACQUIRE_POINT_PFP,&rgp);
   assert(releases==1 && last_event==V_028A90_CACHE_FLUSH_AND_INV_TS_EVENT);
   assert(data[0]==V_028A90_VS_PARTIAL_FLUSH && data[1]==V_028A90_PS_PARTIAL_FLUSH && data[2]==V_028A90_CS_PARTIAL_FLUSH);
   for(unsigned j=0;j<n;j++) assert(data[j]!=V_028A90_FLUSH_AND_INV_DB_META);
 }
 n=releases=0;
 gfx10_cs_emit_cache_flush(&s,GFX10_3,&count,4096,RADV_CMD_FLAG_FLUSH_AND_INV_DB,RADV_PWS_ACQUIRE_POINT_PFP,&rgp);
 assert(last_event==V_028A90_FLUSH_AND_INV_DB_DATA_TS && data[0]==V_028A90_FLUSH_AND_INV_DB_META);
 puts("PASS: 4 raster-state restores; 2 full-depth flush/drain orders; legacy depth control unchanged. GPU not run.");
}
'''
src=a.out/'command-state.c'; src.write_text(text)
exe=a.out/'command-state.exe'
proc=subprocess.run([str(a.zig),'cc','-O2',str(src),'-o',str(exe),
                     '-I'+str(a.mesa/'src/amd/common'),'-I'+str(a.mesa/'src/amd/packets'),
                     '-I'+str(a.mesa_build/'src/amd/common')],text=True,capture_output=True)
(a.out/'command-state-build.log').write_text(proc.stdout+proc.stderr)
if proc.returncode: raise RuntimeError('command-state-build.log: compilation failed')
proc=subprocess.run([str(exe)],text=True,capture_output=True)
(a.out/'command-state.log').write_text(proc.stdout+proc.stderr)
if proc.returncode: raise RuntimeError('command-state.log: control failed')
print(proc.stdout)
