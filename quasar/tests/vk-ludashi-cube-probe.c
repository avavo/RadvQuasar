/* SPDX-License-Identifier: MIT */
/* Independent timing harness for the Ludashi cube workloads. Supply separately
 * compiled upstream shaders as ludashi-cube.vert.spv and ludashi-cube.frag.spv. */
#define main quasar_scenes_main
#include "../tools/vk-scenes.c"
#undef main
#include <time.h>
#include <math.h>
static int cmp_double(const void *a, const void *b) {
    double x=*(const double *)a, y=*(const double *)b;
    return (x>y)-(x<y);
}
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    spv_dir = argv[2]; out_dir = "."; scene_name = "cube";
    init_vulkan(argv[1]);
#define LOAD(x) PFN_##x x=(PFN_##x)vkGetDeviceProcAddr(dev,#x); if(!x) return 3
    LOAD(vkCreateQueryPool); LOAD(vkCmdResetQueryPool); LOAD(vkCmdWriteTimestamp);
    LOAD(vkGetQueryPoolResults); LOAD(vkFreeCommandBuffers);
    uint32_t n=0; vkGetPhysicalDeviceQueueFamilyProperties(phys,&n,NULL);
    VkQueueFamilyProperties *families=calloc(n,sizeof(*families));
    vkGetPhysicalDeviceQueueFamilyProperties(phys,&n,families);
    uint32_t bits=families[qfam].timestampValidBits; free(families);
    if (!bits || props.limits.timestampPeriod<=0) return 4;
    VkQueryPool pool;
    VkQueryPoolCreateInfo qi={.sType=VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,.queryType=VK_QUERY_TYPE_TIMESTAMP,.queryCount=2};
    VKC(vkCreateQueryPool(dev,&qi,NULL,&pool));
    Img color=img_new(VK_FORMAT_R8G8B8A8_UNORM,640,640,1,1,VK_SAMPLE_COUNT_1_BIT,U_RT);
    Img depth=img_new(VK_FORMAT_D16_UNORM,640,640,1,1,VK_SAMPLE_COUNT_1_BIT,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);
    RpDesc desc={.ncolor=1,.color={VK_FORMAT_R8G8B8A8_UNORM},.depth=VK_FORMAT_D16_UNORM,
                 .depth_final=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkRenderPass rp=rp_new(&desc); VkImageView views[]={color.view,depth.view};
    VkFramebuffer fb=fb_new(rp,2,views,640,640);
    PipeDesc pd=pipe_defaults(rp,"ludashi-cube.vert","ludashi-cube.frag",1);
    pd.depth_test=pd.depth_write=true; pd.depth_op=VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipeline pipe=pipe_new(&pd);
    const unsigned draws[3]={8,3,5}, instances[3]={48,12,24}, cols[3]={8,4,6}, steps[3]={0,8,4};
    const struct timespec pacing={.tv_sec=0,.tv_nsec=16000000};
    for(unsigned p=0;p<3;p++) {
        double times[140];
        for(unsigned frame=0;frame<172;frame++) {
            VkCommandBuffer cb=cb_begin();
            vkCmdResetQueryPool(cb,pool,0,2);
            vkCmdWriteTimestamp(cb,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,pool,0);
            VkClearValue clear[2]={ {.color={{0.02f,0.03f,0.055f,1.0f}}}, {.depthStencil={1.0f,0}} };
            rp_begin(cb,rp,fb,640,640,2,clear); rect(cb,0,0,640,640);
            vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipe);
            for(unsigned j=0;j<draws[p];j++) {
                float angle=0.65f+(float)j*0.047f;
                float pc[8]={cosf(angle),sinf(angle),cosf(angle*0.75f),sinf(angle*0.75f),
                             0.0f,(float)steps[p],(float)cols[p],(float)instances[p]};
                vkCmdPushConstants(cb,playout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(pc),pc);
                vkCmdDraw(cb,36,instances[p],0,0);
            }
            vkCmdEndRenderPass(cb); vkCmdWriteTimestamp(cb,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,pool,1);
            cb_submit(cb);
            if(frame>=32) {
                uint64_t ticks[2]={0}; VKC(vkGetQueryPoolResults(dev,pool,0,2,sizeof(ticks),ticks,sizeof(uint64_t),VK_QUERY_RESULT_64_BIT|VK_QUERY_RESULT_WAIT_BIT));
                uint64_t delta=ticks[1]-ticks[0]; if(bits<64) delta&=(UINT64_MAX>>(64-bits));
                times[frame-32]=(double)delta*props.limits.timestampPeriod/1e6;
            }
            vkFreeCommandBuffers(dev,cpool,1,&cb); nanosleep(&pacing,NULL);
        }
        qsort(times,140,sizeof(times[0]),cmp_double);
        double median=(times[69]+times[70])*0.5;
        printf("CUBE_PROFILE %u median_ms=%.6f p95_ms=%.6f gpu_fps=%.1f\n",p,median,times[133],1000.0/median);
        fflush(stdout);
    }
    return 0;
}
