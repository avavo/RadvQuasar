/* SPDX-License-Identifier: MIT */
#include "quasar_device_contract.h"
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#undef NDEBUG
#include <assert.h>
#define MAX2(a,b) ((a)>(b)?(a):(b))
#define util_bitcount(x) __builtin_popcount(x)
#define u_foreach_bit(i,m) for (unsigned i=0; i<32; ++i) if ((m)&(1u<<i))
struct ac_cmdbuf { unsigned cdw; uint32_t buf[1024]; };
struct radv_cmd_stream { struct ac_cmdbuf *b; };
struct radv_physical_device { struct { enum quasar_soc xclipse_model; int gfx_level; bool has_taskmesh_indirect0_bug; } info; };
struct radv_device { struct radv_physical_device *pdev; };
struct radv_cmd_state { struct { uint32_t view_mask; } render; struct { uint64_t mec_inv_pred_va; } cond_render; };
struct radv_draw_info { uint64_t indirect_va,count_va; uint32_t count,stride; };
static const struct radv_physical_device *radv_device_physical(const struct radv_device *d) { return d->pdev; }
static void ac_emit_cp_cond_exec(struct ac_cmdbuf *cs, int level, uint64_t va, uint32_t count, bool invert)
{
   assert(level >= 7 && !invert);
   unsigned p = cs->cdw;
   assert(p + 5 <= 1024);
   cs->buf[p]=1; cs->buf[p+1]=(uint32_t)va; cs->buf[p+2]=(uint32_t)(va>>32);
   cs->buf[p+3]=0; cs->buf[p+4]=count; cs->cdw+=5;
}
static uint32_t *radv_cs_begin_compute_predication(const struct radv_device *d, struct radv_cmd_state *s,
                                                   struct radv_cmd_stream *cs)
{
   if (!s->cond_render.mec_inv_pred_va) return NULL;
   unsigned p = cs->b->cdw;
   ac_emit_cp_cond_exec(cs->b, d->pdev->info.gfx_level, s->cond_render.mec_inv_pred_va, 0, false);
   return &cs->b->buf[p+4];
}
static void radv_cs_end_compute_predication(struct radv_cmd_stream *cs, uint32_t *count)
{
   if (count) *count = (uint32_t)(&cs->b->buf[cs->b->cdw] - count - 1);
}
static void radv_cs_emit_dispatch_taskmesh_indirect_multi_ace_packet(const struct radv_device *d,
   struct radv_cmd_state *s, struct radv_cmd_stream *cs, uint64_t va, uint32_t n, uint64_t cv, uint32_t stride)
{
   (void)d;(void)s;(void)va;(void)n;(void)cv;(void)stride;
   cs->b->buf[cs->b->cdw]=2; cs->b->cdw+=11;
}
static void radv_cs_emit_dispatch_taskmesh_gfx_packet(const struct radv_device *d,struct radv_cmd_state *s,
                                                      struct radv_cmd_stream *cs)
{ (void)d;(void)s; cs->b->buf[cs->b->cdw]=3; cs->b->cdw+=5; }
static void radv_emit_view_index(const struct radv_physical_device *p,struct radv_cmd_state *s,
                                 struct radv_cmd_stream *cs,unsigned view)
{ (void)p;(void)s;(void)view; cs->b->buf[cs->b->cdw]=4;cs->b->cdw+=3; }

#include "tested_taskmesh_count.inc"

static unsigned execute(const struct ac_cmdbuf *cs,unsigned start,uint32_t gpu_count,bool render_enabled)
{
   unsigned work=0;
   for (unsigned i=start;i<cs->cdw;) {
      switch (cs->buf[i]) {
      case 1: {
         uint64_t va=(uint64_t)cs->buf[i+1]|((uint64_t)cs->buf[i+2]<<32);
         unsigned skip=cs->buf[i+4];
         bool enabled=va==0x1000 ? gpu_count!=0 : render_enabled;
         i+=5+(enabled?0:skip); assert(i<=cs->cdw); break;
      }
      case 2: ++work; i+=11; break;
      case 3: work+=render_enabled; i+=5; break;
      case 4: i+=3; break;
      default: assert(false);
      }
   }
   return work;
}
int main(void)
{
   const enum quasar_soc models[]={QUASAR_SOC_530,QUASAR_SOC_540,QUASAR_SOC_920,QUASAR_SOC_940};
   const uint32_t masks[]={0,1,0x80000003u,0xffffffffu};
   unsigned cases=0;
   for (unsigned mi=0;mi<4;++mi) for (unsigned vi=0;vi<4;++vi)
      for (unsigned bug=0;bug<2;++bug) for (unsigned pred=0;pred<2;++pred) for (unsigned cnt=0;cnt<3;++cnt) {
         struct radv_physical_device p={.info={models[mi],103,bug}};
         struct radv_device d={&p};
         struct radv_cmd_state s={.render={masks[vi]},.cond_render={pred?0x2000:0}};
         struct radv_draw_info info={.indirect_va=0x3000,.count_va=0x1000,.count=4,.stride=12};
         struct ac_cmdbuf g={.cdw=13},a={.cdw=7}; struct radv_cmd_stream gs={&g},as={&a};
         radv_emit_indirect_taskmesh_draw_packets(&d,&s,&gs,&as,&info);
         unsigned views=MAX2(1,util_bitcount(masks[vi]));
         assert(execute(&g,13,cnt,true)==((cnt||!bug)?views:0));
         assert(execute(&a,7,cnt,true)==((cnt||!bug)?views:0));
         if (pred) assert(execute(&a,7,cnt,false)==0);
         ++cases;
      }
   struct radv_physical_device p={.info={QUASAR_SOC_OTHER,103,true}};
   struct radv_device d={&p}; struct radv_cmd_state s={0};
   struct radv_draw_info info={.count=1,.count_va=0x1000};
   struct ac_cmdbuf g={0},a={0}; struct radv_cmd_stream gs={&g},as={&a};
   radv_emit_indirect_taskmesh_draw_packets(&d,&s,&gs,&as,&info);
   assert(g.cdw==5 && a.cdw==11);
   ++cases;
   printf("taskmesh_count_guard=PASS cases=%u gpu_tested=0\n",cases);
   return 0;
}
