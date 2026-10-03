#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main
#include <math.h>

static VkDescriptorSetLayout layouts[3];
static VkDescriptorSet sets[3];
static Buf constants[3];
static Buf convolution_weights;
static const uint32_t weight_bits[7] = {0x3ca7ef9e,0x3daf1aa0,0x3e6d9168,0x3ea5e354,0x3e6d9168,0x3daf1aa0,0x3ca7ef9e};
static uint32_t width = 128, height = 64, overlay_width = 128, overlay_height = 64;
static bool marker_texture;

static void make_sets(Img *scene, Img *overlay, bool convolution)
{
    VkDescriptorSetLayoutBinding b[4] = {0};
    for (unsigned i = 0; i < 4; i++)
        b[i] = (VkDescriptorSetLayoutBinding){i, i < 2 ? VK_DESCRIPTOR_TYPE_SAMPLER :
            VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo li = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 4, .pBindings = b};
    if (convolution) { li.bindingCount=2; b[1].descriptorType=VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE; }
    VKC(vkCreateDescriptorSetLayout(dev, &li, NULL, &layouts[0]));
    for (unsigned i = 0; i < 3; i++)
        b[i] = (VkDescriptorSetLayoutBinding){i, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1,
            VK_SHADER_STAGE_ALL_GRAPHICS, NULL};
    li.bindingCount = convolution ? 2 : 1;
    VKC(vkCreateDescriptorSetLayout(dev, &li, NULL, &layouts[1]));
    li.bindingCount = 3;
    VKC(vkCreateDescriptorSetLayout(dev, &li, NULL, &layouts[2]));
    VkPipelineLayoutCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 3, .pSetLayouts = layouts};
    VKC(vkCreatePipelineLayout(dev, &pi, NULL, &playout));
    VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_SAMPLER, 2},
        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 2}, {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 5}};
    VkDescriptorPoolCreateInfo pool = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 3, .poolSizeCount = 3, .pPoolSizes = sizes};
    VKC(vkCreateDescriptorPool(dev, &pool, NULL, &dpool));
    VkDescriptorSetAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = dpool, .descriptorSetCount = 3, .pSetLayouts = layouts};
    VKC(vkAllocateDescriptorSets(dev, &ai, sets));
    VkSampler samplers[2];
    for (unsigned i = 0; i < 2; i++) {
        VkSamplerCreateInfo si = {.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
            .magFilter = VK_FILTER_LINEAR, .minFilter = VK_FILTER_LINEAR,
            .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
            .addressModeU = i ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT,
            .addressModeV = i ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT,
            .addressModeW = i ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT,
            .maxLod = 15};
        VKC(vkCreateSampler(dev, &si, NULL, &samplers[i]));
    }
    VkDescriptorImageInfo images[] = {{samplers[0], VK_NULL_HANDLE, 0},
        {samplers[1], VK_NULL_HANDLE, 0}, {VK_NULL_HANDLE, scene->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
        {VK_NULL_HANDLE, overlay->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
    VkWriteDescriptorSet writes[9] = {0};
    for (unsigned i = 0; i < 4; i++)
        writes[i] = (VkWriteDescriptorSet){.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = sets[0], .dstBinding = i, .descriptorCount = 1,
            .descriptorType = i < 2 ? VK_DESCRIPTOR_TYPE_SAMPLER : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
            .pImageInfo = &images[i]};
    VkDescriptorBufferInfo bi[3];
    for (unsigned i = 0; i < 3; i++) {
        constants[i] = buf_new(i == 2 ? 368 : i == 1 ? 160 : 96, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        bi[i] = (VkDescriptorBufferInfo){constants[i].buf, 0, constants[i].size};
        writes[4 + i] = (VkWriteDescriptorSet){.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = sets[2], .dstBinding = i, .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &bi[i]};
    }
    writes[7] = writes[4];
    writes[7].dstSet = sets[1];
    if (convolution) {
        writes[0].pImageInfo=&images[1];
        writes[1].descriptorType=VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        writes[1].pImageInfo=&images[2];
        vkUpdateDescriptorSets(dev,2,writes,0,NULL);
        convolution_weights=buf_new(112,VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        for (unsigned i=0;i<7;i++) memcpy(convolution_weights.map+i*16,&weight_bits[i],4);
        ((float *)convolution_weights.map)[15]=1;
        VkDescriptorBufferInfo wi={convolution_weights.buf,0,112};
        writes[8]=writes[7]; writes[8].dstBinding=1; writes[8].pBufferInfo=&wi;
        vkUpdateDescriptorSets(dev,5,&writes[4],0,NULL);
    } else {
        vkUpdateDescriptorSets(dev,8,writes,0,NULL);
    }
}

static uint8_t pattern(unsigned x, unsigned y, unsigned channel, bool overlay)
{
    if (overlay && marker_texture) return (uint8_t)((y*overlay_width+x+1)>>(channel*8));
    if (channel == 3) return 255;
    if (!overlay) return (uint8_t)(64 + ((x / 8 + y / 8 + channel) % 3) * 64);
    return (uint8_t)(32 + ((x / 4 + 3 * (y / 4) + channel * 2) % 7) * 32);
}

static float pattern_sample(float u, float v, unsigned c, bool overlay)
{
    const uint32_t w = overlay ? overlay_width : width, h = overlay ? overlay_height : height;
    float px = u * w - 0.5f, py = v * h - 0.5f;
    int x = (int)floorf(px), y = (int)floorf(py);
    float fx = px - floorf(px), fy = py - floorf(py), value = 0;
    for (int j = 0; j < 2; j++)
        for (int i = 0; i < 2; i++) {
            int tx = x+i, ty = y+j;
            if (overlay) {
                tx = (tx+(int)w*8)%(int)w;
                ty = (ty+(int)h*8)%(int)h;
            } else {
                tx = tx < 0 ? 0 : tx >= (int)w ? (int)w-1 : tx;
                ty = ty < 0 ? 0 : ty >= (int)h ? (int)h-1 : ty;
            }
            value += pattern(tx,ty,c,overlay) * (i ? fx : 1-fx) * (j ? fy : 1-fy);
        }
    return value;
}

static Img texture(bool overlay)
{
    const uint32_t w = overlay ? overlay_width : width, h = overlay ? overlay_height : height;
    Img im = img_new(VK_FORMAT_R8G8B8A8_UNORM, w, h, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
    Buf upload = buf_new(w * h * 4, 0);
    for (unsigned y = 0; y < h; y++)
        for (unsigned x = 0; x < w; x++)
            for (unsigned c = 0; c < 4; c++)
                upload.map[(y * w + x) * 4 + c] = pattern(x, y, c, overlay);
    VkCommandBuffer cb = cb_begin();
    barrier(cb, &im, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .imageExtent = {w, h, 1}};
    vkCmdCopyBufferToImage(cb, upload.buf, im.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
    barrier(cb, &im, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    cb_submit(cb);
    return im;
}

static unsigned run_case(const char *vs, const char *fs, const char *tag, unsigned mode)
{
    memset(constants[1].map, 0, constants[1].size);
    memset(constants[2].map, 0, constants[2].size);
    memset(constants[0].map, 0, constants[0].size);
    float *cb0 = (float *)constants[0].map;
    cb0[9] = 1;
    cb0[12] = 1; cb0[15] = 1;
    cb0[22] = width; cb0[23] = height;
    if (mode == 1) { cb0[12] = 0; cb0[13] = 1; cb0[14] = 1; cb0[15] = 0; }
    if (mode == 2) { cb0[12] = 2; cb0[15] = 2; }
    if (mode >= 3) { cb0[12] = -1; cb0[15] = -1; }
    if (mode == 4) {
        cb0[8]=1.0f/1280; cb0[9]=1.0f/720; cb0[10]=1280; cb0[11]=720;
        cb0[17]=-4.0f/3; cb0[18]=-2.0f/3; cb0[20]=2; cb0[22]=1280; cb0[23]=720;
    }
    if (mode >= 5) {
        cb0[8]=1.0f/width; cb0[9]=1.0f/height;
        cb0[10]=width; cb0[11]=height; cb0[12]=0.6f; cb0[13]=-0.6f; cb0[14]=1;
        VkDescriptorBufferInfo bi={mode==5 ? convolution_weights.buf : constants[0].buf,
            0,mode==5 ? 112 : constants[0].size};
        VkWriteDescriptorSet write={.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=sets[1],
            .dstBinding=0,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,.pBufferInfo=&bi};
        vkUpdateDescriptorSets(dev,1,&write,0,NULL);
    }
    float *matrix = (float *)constants[1].map;
    matrix[0] = matrix[5] = matrix[10] = matrix[15] = 1;
    matrix = (float *)(constants[2].map + 272);
    matrix[0] = matrix[5] = matrix[10] = matrix[15] = 1;
    float vertices[] = {-1,-1,0,0,0, 3,-1,0,2,0, -1,3,0,0,2};
    if (mode == 4) {
        for (unsigned i=0; i<3; i++) {
            vertices[i*5]=(vertices[i*5]+1)*0.5f;
            vertices[i*5+1]=(vertices[i*5+1]+1)*0.5f;
        }
        matrix[0]=2; matrix[5]=-2; matrix[10]=0.009901f;
        matrix[12]=-1; matrix[13]=1; matrix[14]=0.990099f;
    }
    Buf vb = buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, vertices, sizeof(vertices));
    Img target = img_new(VK_FORMAT_R8G8B8A8_UNORM, width, height, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    RpDesc rd = {.ncolor = 1, .color = {target.fmt}, .color_final = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL};
    VkRenderPass rp = rp_new(&rd);
    VkFramebuffer fb = fb_new(rp, 1, &target.view, width, height);
    PipeDesc pd = pipe_defaults(rp, vs, fs, 1);
    pd.nbind = 2;
    pd.bind[0] = (VkVertexInputBindingDescription){0, 20, VK_VERTEX_INPUT_RATE_VERTEX};
    pd.bind[1] = (VkVertexInputBindingDescription){1, 20, VK_VERTEX_INPUT_RATE_VERTEX};
    pd.nattr = 2;
    pd.attr[0] = (VkVertexInputAttributeDescription){0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0};
    pd.attr[1] = (VkVertexInputAttributeDescription){1, 1, VK_FORMAT_R32G32_SFLOAT, 12};
    pd.blend[0].colorWriteMask = 7;
    VkPipeline pipeline = pipe_new(&pd);
    Buf output = buf_new(width * height * 4 + 512, 0);
    memset(output.map, 0xa5, output.size);
    VkCommandBuffer cb = cb_begin();
    VkClearValue clear = {.color = {{1, 0, 1, 1}}};
    rp_begin(cb, rp, fb, width, height, 1, &clear);
    rect(cb, 0, 0, width, height);
    if (mode == 4) {
        VkViewport vp={0,height,width,-(float)height,0,1};
        vkCmdSetViewport(cb,0,1,&vp);
    }
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    VkDeviceSize offsets[] = {0,0};
    VkBuffer vertex_buffers[] = {vb.buf,vb.buf};
    vkCmdBindVertexBuffers(cb, 0, 2, vertex_buffers, offsets);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, playout, 0, 3, sets, 0, NULL);
    vkCmdDraw(cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(cb);
    barrier(cb, &target, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    VkBufferImageCopy copy = {.bufferOffset = 256, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .imageExtent = {width, height, 1}};
    vkCmdCopyImageToBuffer(cb, target.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, output.buf, 1, &copy);
    mem_barrier(cb);
    cb_submit(cb);
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.bin", out_dir, tag);
    FILE *f = fopen(path, "wb");
    if (!f) exit(2);
    if (fwrite(output.map + 256, 1, width * height * 4, f) != width * height * 4) exit(2);
    fclose(f);
    unsigned wrong = 0, guards = 0, first = 0, want_first = 0, got_first = 0;
    for (unsigned y = 0; y < height; y++)
        for (unsigned x = 0; x < width; x++)
            for (unsigned c = 0; c < 3; c++) {
                float u = (x+0.5f)/width, v = (y+0.5f)/height;
                if (mode == 1) { float tmp=u; u=v; v=tmp; }
                if (mode == 2) { u*=2; v*=2; }
                if (mode >= 3) { u=-u; v=-v; }
                float su=(x+0.5f)/width, sv=(y+0.5f)/height;
                if (mode == 4) { su-=cb0[16+c*2]/cb0[22]; sv-=cb0[17+c*2]/cb0[23]; }
                float result=pattern_sample(u,v,c,true)*(1-pattern_sample(u,v,3,true)/255+
                    pattern_sample(su,sv,c,false)/255);
                unsigned want=(unsigned)(fminf(255,result)+0.5f);
                if (mode >= 5) {
                    float value=0;
                    for (unsigned j=0;j<7;j++) {
                        float weight;
                        memcpy(&weight,&weight_bits[j],4);
                        value+=weight*pattern_sample(su+(mode==6 ? ((int)j-3)*0.6f/width : 0),
                            sv+(mode==5 ? ((int)j-3)*0.6f/height : 0),c,false);
                    }
                    want=(unsigned)(value+0.5f);
                }
                unsigned index = (y * width + x) * 4 + c;
                unsigned got = output.map[256 + index];
                if (abs((int)want-(int)got)>1) {
                    if (!wrong) { first=index; want_first=want; got_first=got; }
                    wrong++;
                }
            }
    for (unsigned i = 0; i < 256; i++)
        guards += (output.map[i] != 0xa5) + (output.map[256 + width*height*4+i] != 0xa5);
    printf("CUPHEAD_PASS case=%s wrong=%u guard_violations=%u first=%u expected=%u actual=%u\n",
        tag, wrong, guards, first, want_first, got_first);
    return wrong || guards;
}

int main(int argc, char **argv)
{
    if (argc != 4 && argc != 5) { fprintf(stderr, "usage: probe <icd|system> <private-spv-dir> <output-dir> [large]\n"); return 2; }
    if (argc == 5) {
        if (strcmp(argv[4], "large") && strcmp(argv[4], "marker") && strcmp(argv[4], "marker2")) return 2;
        marker_texture=strncmp(argv[4], "marker", 6)==0;
        width=1280; height=720; overlay_width=1024; overlay_height=512;
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2]; out_dir = argv[3];
    probe_api_version = VK_API_VERSION_1_3;
    probe_clip_cull = true;
    VkPhysicalDeviceVulkan12Features features = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
        .vulkanMemoryModel=VK_TRUE};
    VkPhysicalDeviceVulkan11Features features11 = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
        .pNext=&features, .shaderDrawParameters=VK_TRUE};
    probe_device_features = &features11;
    init_vulkan(argv[1]);
    if (argc==5 && !strcmp(argv[4],"marker2")) { Img padding=texture(true); (void)padding; }
    Img a = texture(false), b = texture(true);
    make_sets(&a, &b, false);
    unsigned failed = 0;
    failed += run_case("qv-20ff93b1dd02824f-vs", "qv-20ff93b1dd02824f-fs", "identity", 0);
    failed += run_case("qv-20ff93b1dd02824f-vs", "qv-20ff93b1dd02824f-fs", "transpose", 1);
    failed += run_case("qv-20ff93b1dd02824f-vs", "qv-20ff93b1dd02824f-fs", "repeat", 2);
    failed += run_case("qv-20ff93b1dd02824f-vs", "qv-20ff93b1dd02824f-fs", "negative", 3);
    failed += run_case("qv-20ff93b1dd02824f-vs", "qv-20ff93b1dd02824f-fs", "captured-transform", 4);
    make_sets(&a,&b,true);
    failed += run_case("qv-e8dc681fc8866668-vs", "qv-e8dc681fc8866668-fs", "vertical-filter", 5);
    failed += run_case("qv-0234498a5dc6de29-vs", "qv-0234498a5dc6de29-fs", "horizontal-filter", 6);
    printf("CUPHEAD_PASS cases=7 failed=%u game_tested=0\n", failed);
    return failed ? 1 : 0;
}
