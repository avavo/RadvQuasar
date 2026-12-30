/* SPDX-License-Identifier: MIT */
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop

static VkPhysicalDeviceVulkan12Features enabled = {
    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
    .shaderSampledImageArrayNonUniformIndexing = VK_TRUE,
    .samplerFilterMinmax = VK_TRUE,
};

static bool bc6h_mode;
static bool bc6h_dual_mode;

static void check_features(void)
{
    PFN_vkGetPhysicalDeviceFeatures2 query = (PFN_vkGetPhysicalDeviceFeatures2)gipa(inst, "vkGetPhysicalDeviceFeatures2");
    VkPhysicalDeviceVulkan12Features supported = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    VkPhysicalDeviceFeatures2 features = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &supported};
    if (!query) { puts("nonuniform_filter=SKIP no_features2"); exit(3); }
    query(phys, &features);
    if (!supported.shaderSampledImageArrayNonUniformIndexing ||
        (!bc6h_mode && (!supported.samplerFilterMinmax ||
         !fmt_has(VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_MINMAX_BIT, "minmax")))) {
        puts("nonuniform_filter=SKIP missing_features"); exit(3);
    }
}

int main(int argc, char **argv)
{
    if (argc != 3 && (argc != 4 || (strcmp(argv[3], "--bc6h") && strcmp(argv[3], "--bc6h-dual")))) return 2;
    bc6h_mode = argc == 4;
    bc6h_dual_mode = bc6h_mode && !strcmp(argv[3], "--bc6h-dual");
    if (bc6h_mode) enabled.samplerFilterMinmax = VK_FALSE;
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    probe_api_version = VK_API_VERSION_1_2;
    probe_check_device_capabilities = check_features;
    probe_device_features = &enabled;
    init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA

    static const uint8_t red[2][4] = {{0, 64, 128, 192}, {255, 191, 127, 63}};
    Img images[2];
    VkSampler samplers[2];
    for (unsigned i = 0; i < 2; ++i) {
        if (bc6h_dual_mode && i == 1) {
            /* Sample both signedness views of the same image in one draw. */
            images[1] = images[0];
            VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                .image = images[0].img, .viewType = VK_IMAGE_VIEW_TYPE_2D,
                .format = VK_FORMAT_BC6H_SFLOAT_BLOCK,
                .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
            VKC(vkCreateImageView(dev, &vi, NULL, &images[1].view));
            samplers[1] = smp_simple(VK_FILTER_LINEAR);
            continue;
        }
        if (bc6h_mode && i == 0) {
            /* Deterministic BC6H blocks with varied endpoints and indices. */
            uint8_t blocks[64 / 4 * (64 / 4) * 16];
            uint32_t state = 0x6bc60001u;
            for (unsigned p = 0; p < sizeof(blocks); ++p) {
                state ^= state << 13; state ^= state >> 17; state ^= state << 5;
                blocks[p] = (uint8_t)state;
            }
            for (unsigned p = 0; p < sizeof(blocks); p += 16)
                blocks[p] = (blocks[p] & ~3u) | 3u;
            probe_image_create_flags = bc6h_dual_mode ? VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT : 0;
            images[i] = img_new(VK_FORMAT_BC6H_UFLOAT_BLOCK, 64, 64, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
            probe_image_create_flags = 0;
            img_upload(&images[i], VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, blocks, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            samplers[i] = smp_simple(VK_FILTER_LINEAR);
            continue;
        }
        uint8_t pixels[16];
        for (unsigned p = 0; p < 4; ++p) {
            pixels[4 * p] = red[i][p]; pixels[4 * p + 1] = 0;
            pixels[4 * p + 2] = 0; pixels[4 * p + 3] = 255;
        }
        images[i] = img_new(VK_FORMAT_R8G8B8A8_UNORM, 2, 2, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
        img_upload(&images[i], VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, pixels, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (bc6h_mode) {
            samplers[i] = smp_simple(VK_FILTER_LINEAR);
            continue;
        }
        VkSamplerReductionModeCreateInfo reduction = {.sType = VK_STRUCTURE_TYPE_SAMPLER_REDUCTION_MODE_CREATE_INFO,
            .reductionMode = i ? VK_SAMPLER_REDUCTION_MODE_MAX : VK_SAMPLER_REDUCTION_MODE_MIN};
        VkSamplerCreateInfo si = {.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, .pNext = &reduction,
            .magFilter = VK_FILTER_LINEAR, .minFilter = VK_FILTER_LINEAR,
            .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST, .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
            .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
            .maxLod = 0};
        VKC(vkCreateSampler(dev, &si, NULL, &samplers[i]));
    }
    VkDescriptorSetLayoutBinding binding = {.binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 2, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT};
    VkDescriptorSetLayoutCreateInfo li = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 1, .pBindings = &binding};
    VkDescriptorSetLayout array_layout;
    VKC(vkCreateDescriptorSetLayout(dev, &li, NULL, &array_layout));
    VkPipelineLayoutCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &array_layout};
    VkPipelineLayout array_pipeline_layout;
    VKC(vkCreatePipelineLayout(dev, &pi, NULL, &array_pipeline_layout));
    playout = array_pipeline_layout;
    VkDescriptorSetAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = dpool, .descriptorSetCount = 1, .pSetLayouts = &array_layout};
    VkDescriptorSet set;
    VKC(vkAllocateDescriptorSets(dev, &ai, &set));
    VkDescriptorImageInfo infos[2] = {{samplers[0], images[0].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                     {samplers[1], images[1].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
    VkWriteDescriptorSet write = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set,
        .descriptorCount = 2, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = infos};
    vkUpdateDescriptorSets(dev, 1, &write, 0, NULL);

    enum { WIDTH = 32, HEIGHT = 32 };
    const unsigned bytes_per_pixel = bc6h_mode ? 16 : 4;
    Target target = target_begin(bc6h_mode ? VK_FORMAT_R32G32B32A32_SFLOAT : VK_FORMAT_R8G8B8A8_UNORM, WIDTH, HEIGHT);
    PipeDesc pd = pipe_defaults(target.rp, "fstri.vert", bc6h_mode ? "nonuniform-bc6h.frag" : "nonuniform-filter.frag", 1);
    VkPipeline pipe = pipe_new(&pd);
    vkCmdBindPipeline(target.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
    ds_bind(target.cb, set);
    vkCmdDraw(target.cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(target.cb);
    finish(target.cb);
    Buf readback = buf_new(WIDTH * HEIGHT * bytes_per_pixel + 512, 0);
    read_image(&target.rt, &readback, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    unsigned wrong = 0, guards = 0;
    if (bc6h_mode) {
        for (unsigned i = 0; i < 256; ++i)
            guards += readback.map[i] != 0xa5 || readback.map[256 + WIDTH * HEIGHT * bytes_per_pixel + i] != 0xa5;
        printf("nonuniform_bc6h=CAPTURE hash=%016llx guards=%u\n",
               (unsigned long long)fnv(readback.map + 256, WIDTH * HEIGHT * bytes_per_pixel), guards);
        return guards ? 1 : 0;
    }
    for (unsigned y = 0; y < HEIGHT; ++y)
        for (unsigned x = 0; x < WIDTH; ++x) {
            unsigned i = (x ^ y) & 1;
            const uint8_t expected[2][4] = {{0, 192, 192, 64}, {255, 63, 63, 191}};
            const uint8_t *actual = readback.map + 256 + 4 * (y * WIDTH + x);
            for (unsigned c = 0; c < 4; ++c)
                wrong += abs((int)actual[c] - expected[i][c]) > 1;
        }
    for (unsigned i = 0; i < 256; ++i)
        guards += readback.map[i] != 0xa5 || readback.map[256 + WIDTH * HEIGHT * 4 + i] != 0xa5;
    printf("nonuniform_filter=%s wrong=%u guards=%u\n", wrong || guards ? "FAIL" : "PASS", wrong, guards);
    return wrong || guards ? 1 : 0;
}
