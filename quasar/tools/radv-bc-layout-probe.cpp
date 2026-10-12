/* SPDX-License-Identifier: MIT
 * Host-only Addrlib probe. Input: width height layers mips bytes_per_block.
 * Mirrors the existing GFX10_3 preferred-surface inputs, with/without the
 * PREFER_4K_ALIGNMENT flag. This validates sizes, not GPU sampling/copies.
 */
#include "addrinterface.h"
#include <cstdio>
#include <cstdlib>

static void *ADDR_API alloc_mem(const ADDR_ALLOCSYSMEM_INPUT *in) { return malloc(in->sizeInBytes); }
static ADDR_E_RETURNCODE ADDR_API free_mem(const ADDR_FREESYSMEM_INPUT *in) { free(in->pVirtAddr); return ADDR_OK; }

static int surface(ADDR_HANDLE lib, unsigned w, unsigned h, unsigned layers, unsigned mips,
                   unsigned bpe, bool compact, unsigned long long *bytes, unsigned *swizzle, unsigned *alignment)
{
   ADDR2_COMPUTE_SURFACE_INFO_INPUT in = {};
   in.size = sizeof(in);
   in.format = bpe == 8 ? ADDR_FMT_BC1 : ADDR_FMT_BC3;
   in.flags.texture = 1;
   in.flags.opt4space = 1;
   in.resourceType = ADDR_RSRC_TEX_2D;
   in.width = w; in.height = h; in.numSlices = layers; in.numMipLevels = mips;
   in.numSamples = in.numFrags = 1;
   ADDR2_GET_PREFERRED_SURF_SETTING_INPUT pref = {};
   ADDR2_GET_PREFERRED_SURF_SETTING_OUTPUT chosen = {};
   pref.size = sizeof(pref); chosen.size = sizeof(chosen);
   pref.flags = in.flags; pref.resourceType = in.resourceType; pref.format = in.format;
   pref.resourceLoction = ADDR_RSRC_LOC_INVIS;
   pref.width = w; pref.height = h; pref.numSlices = layers; pref.numMipLevels = mips;
   pref.numSamples = pref.numFrags = 1;
   pref.forbiddenBlock.micro = pref.forbiddenBlock.var = 1;
   if (compact)
      pref.forbiddenBlock.macroThin64KB = pref.forbiddenBlock.macroThick64KB = 1;
   int ret = Addr2GetPreferredSurfaceSetting(lib, &pref, &chosen);
   if (ret != ADDR_OK) return ret;
   in.swizzleMode = chosen.swizzleMode;
   ADDR2_MIP_INFO mip_info[32] = {};
   ADDR2_COMPUTE_SURFACE_INFO_OUTPUT out = {};
   out.size = sizeof(out); out.pMipInfo = mip_info;
   ret = Addr2ComputeSurfaceInfo(lib, &in, &out);
   if (ret == ADDR_OK) { *bytes = out.surfSize; *swizzle = chosen.swizzleMode; *alignment = out.baseAlign; }
   return ret;
}

int main()
{
   ADDR_CREATE_INPUT in = {};
   ADDR_CREATE_OUTPUT out = {};
   in.size = sizeof(in); out.size = sizeof(out);
   /* The S24 capture: ac_gpu_info maps MGFX to Van Gogh for Addrlib. */
   in.chipEngine = 0xD; in.chipFamily = 144; in.chipRevision = 39846400;
   in.regValue.gbAddrConfig = 0x142;
   in.callbacks.allocSysMem = alloc_mem; in.callbacks.freeSysMem = free_mem;
   int ret = AddrCreate(&in, &out);
   if (ret != ADDR_OK) { fprintf(stderr, "AddrCreate failed: %d\n", ret); return 1; }
   unsigned w,h,layers,mips,bpe;
   while (scanf("%u %u %u %u %u", &w,&h,&layers,&mips,&bpe) == 5) {
      if (!w || !h || !layers || !mips || mips > 32 || (bpe != 8 && bpe != 16)) return 2;
      unsigned long long normal = 0, compact = 0;
      unsigned normal_sw = 0, compact_sw = 0, normal_align = 0, compact_align = 0;
      int a = surface(out.hLib,w,h,layers,mips,bpe,false,&normal,&normal_sw,&normal_align);
      int b = surface(out.hLib,w,h,layers,mips,bpe,true,&compact,&compact_sw,&compact_align);
      printf("%d %d %llu %llu %u %u %u %u\n",a,b,normal,compact,normal_sw,compact_sw,normal_align,compact_align);
   }
   AddrDestroy(out.hLib);
   return 0;
}
