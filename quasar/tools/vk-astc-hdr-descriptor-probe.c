/* SPDX-License-Identifier: MIT */
#include <math.h>
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop

static VkPhysicalDeviceDescriptorBufferPropertiesEXT descriptor_properties = {
    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_PROPERTIES_EXT};
static PFN_vkCreateGraphicsPipelines original_create_graphics;

static void capabilities(void)
{
    PFN_vkGetPhysicalDeviceFeatures2 query = (PFN_vkGetPhysicalDeviceFeatures2)gipa(inst, "vkGetPhysicalDeviceFeatures2");
    PFN_vkGetPhysicalDeviceProperties2 properties = (PFN_vkGetPhysicalDeviceProperties2)gipa(inst, "vkGetPhysicalDeviceProperties2");
    if (!query || !properties) exit(2);
    VkPhysicalDeviceDescriptorBufferFeaturesEXT db = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_FEATURES_EXT};
    VkPhysicalDeviceVulkan12Features v12 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = &db};
    VkPhysicalDeviceFeatures2 supported = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &v12};
    query(phys, &supported);
    if (!db.descriptorBuffer || !v12.bufferDeviceAddress || !supported.features.textureCompressionASTC_LDR) {
        printf("astc_hdr_descriptor_probe=UNSUPPORTED no_submit=1 descriptor_buffer=%u address=%u astc_ldr=%u\n",
               db.descriptorBuffer, v12.bufferDeviceAddress, supported.features.textureCompressionASTC_LDR);
        exit(3);
    }
    VkPhysicalDeviceProperties2 props2 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &descriptor_properties};
    properties(phys, &props2);
}

static VKAPI_ATTR VkResult VKAPI_CALL create_graphics(VkDevice device, VkPipelineCache cache, uint32_t count,
    const VkGraphicsPipelineCreateInfo *infos, const VkAllocationCallbacks *allocator, VkPipeline *pipelines)
{
    if (count != 1) return VK_ERROR_INITIALIZATION_FAILED;
    VkGraphicsPipelineCreateInfo info = *infos;
    info.flags |= VK_PIPELINE_CREATE_DESCRIPTOR_BUFFER_BIT_EXT;
    return original_create_graphics(device, cache, count, &info, allocator, pipelines);
}

static Buf descriptor_buffer(VkDeviceSize size)
{
    Buf result = {.size = size};
    VkBufferCreateInfo info = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size,
        .usage = VK_BUFFER_USAGE_RESOURCE_DESCRIPTOR_BUFFER_BIT_EXT | VK_BUFFER_USAGE_SAMPLER_DESCRIPTOR_BUFFER_BIT_EXT |
                 VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT};
    VKC(vkCreateBuffer(dev, &info, NULL, &result.buf));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(dev, result.buf, &req);
    uint32_t type = UINT32_MAX;
    for (uint32_t i = 0; i < memprops.memoryTypeCount; ++i) {
        const VkMemoryPropertyFlags flags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        if ((req.memoryTypeBits & (1u << i)) && (memprops.memoryTypes[i].propertyFlags & flags) == flags) { type = i; break; }
    }
    if (type == UINT32_MAX) exit(2);
    VkMemoryAllocateFlagsInfo flags = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO, .flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
    VkMemoryAllocateInfo allocate = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &flags,
        .allocationSize = req.size, .memoryTypeIndex = type};
    VKC(vkAllocateMemory(dev, &allocate, NULL, &result.mem));
    VKC(vkBindBufferMemory(dev, result.buf, result.mem, 0));
    VKC(vkMapMemory(dev, result.mem, 0, VK_WHOLE_SIZE, 0, (void **)&result.map));
    memset(result.map, 0xa5, size);
    return result;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 5 || (strcmp(argv[3], "133") && strcmp(argv[3], "147")) ||
        (strcmp(argv[4], "ldr") && strcmp(argv[4], "hdr"))) return 2;
    const uint32_t descriptor_format = (uint32_t)strtoul(argv[3], NULL, 10);
    const bool hdr_payload = !strcmp(argv[4], "hdr");
    spv_dir = argv[2];
    probe_api_version = VK_API_VERSION_1_3;
    probe_astc_ldr = true;
    probe_check_device_capabilities = capabilities;
    const char *extensions[] = {VK_EXT_DESCRIPTOR_BUFFER_EXTENSION_NAME};
    probe_device_extensions = extensions;
    probe_device_extension_count = 1;
    VkPhysicalDeviceDescriptorBufferFeaturesEXT db = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_FEATURES_EXT, .descriptorBuffer = VK_TRUE};
    VkPhysicalDeviceVulkan12Features v12 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
        .pNext = &db, .bufferDeviceAddress = VK_TRUE};
    probe_device_features = &v12;
    init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 2;
    EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
#define LOAD_DB(n) PFN_##n n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 2;
    LOAD_DB(vkGetBufferDeviceAddress)
    LOAD_DB(vkGetDescriptorSetLayoutSizeEXT)
    LOAD_DB(vkGetDescriptorSetLayoutBindingOffsetEXT)
    LOAD_DB(vkGetDescriptorEXT)
    LOAD_DB(vkCmdBindDescriptorBuffersEXT)
    LOAD_DB(vkCmdSetDescriptorBufferOffsetsEXT)
#undef LOAD_DB
    VkDescriptorSetLayoutBinding binding = {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo layout = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_DESCRIPTOR_BUFFER_BIT_EXT, .bindingCount = 1, .pBindings = &binding};
    VKC(vkCreateDescriptorSetLayout(dev, &layout, NULL, &dsl));
    VkPushConstantRange range = {VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 64};
    VkPipelineLayoutCreateInfo pipeline_layout = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &dsl, .pushConstantRangeCount = 1, .pPushConstantRanges = &range};
    VKC(vkCreatePipelineLayout(dev, &pipeline_layout, NULL, &playout));
    VkDeviceSize layout_bytes, binding_byte;
    vkGetDescriptorSetLayoutSizeEXT(dev, dsl, &layout_bytes);
    vkGetDescriptorSetLayoutBindingOffsetEXT(dev, dsl, 0, &binding_byte);
    const size_t descriptor_bytes = descriptor_properties.combinedImageSamplerDescriptorSize;
    if (descriptor_bytes < 32 || descriptor_bytes > 256 || layout_bytes > 4096 ||
        binding_byte + descriptor_bytes > layout_bytes) return 2;
    Buf descriptors = descriptor_buffer(layout_bytes);
    const uint32_t width = 16, height = 16;
    const uint16_t hdr[4][4] = {{0x3c00,0x4000,0x4400,0x3c00}, {0x1000,0x0400,0x3800,0x3c00},
        {0x4c00,0x6400,0x7bff,0x3c00}, {0x3400,0x4200,0x5000,0x3c00}};
    const uint16_t ldr[4][4] = {{65535,0,0,65535}, {0,65535,0,65535},
        {0,0,65535,65535}, {65535,65535,65535,65535}};
    Buf upload = buf_new(256, 0), readback = buf_new(width * height * 16 + 512, 0);
    for (unsigned b = 0; b < 16; ++b) {
        const uint16_t *colour = hdr_payload ? hdr[b%4] : ldr[b%4];
        uint32_t words[4] = {hdr_payload ? 0xfffffffcu : 0xfffffdfcu, 0xffffffffu,
            colour[0] | (uint32_t)colour[1] << 16, colour[2] | (uint32_t)colour[3] << 16};
        memcpy(upload.map + b*16, words, 16);
    }
    Img texture = img_new(VK_FORMAT_ASTC_4x4_UNORM_BLOCK, width, height, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
    VkCommandBuffer cb = cb_begin();
    barrier(cb, &texture, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT,0,0,1}, .imageExtent = {width,height,1}};
    vkCmdCopyBufferToImage(cb, upload.buf, texture.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
    barrier(cb, &texture, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    finish(cb);
    VkSampler sampler = smp_simple(VK_FILTER_NEAREST);
    VkDescriptorImageInfo image_info = {sampler, texture.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkDescriptorGetInfoEXT get_info = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_GET_INFO_EXT,
        .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .data.pCombinedImageSampler = &image_info};
    vkGetDescriptorEXT(dev, &get_info, descriptor_bytes, descriptors.map + binding_byte);
    uint32_t *words = (uint32_t *)(descriptors.map + binding_byte);
    const uint32_t original_format = (words[1] >> 20) & 255u;
    if (original_format != 133 || !strstr(props.deviceName, "Xclipse 940")) {
        printf("astc_hdr_descriptor_probe=UNSUPPORTED no_sample_submit=1 actual_format=%u device=%s\n", original_format, props.deviceName);
        return 3;
    }
    words[1] = (words[1] & ~(255u << 20)) | descriptor_format << 20;
    VkBufferDeviceAddressInfo address_info = {.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer = descriptors.buf};
    VkDeviceAddress address = vkGetBufferDeviceAddress(dev, &address_info);
    if (!address) return 2;
    original_create_graphics = vkCreateGraphicsPipelines;
    vkCreateGraphicsPipelines = create_graphics;
    Target target = target_begin(VK_FORMAT_R32G32B32A32_SFLOAT, width, height);
    PipeDesc pd = pipe_defaults(target.rp, "fstri.vert", "tex.frag", 1);
    VkPipeline pipeline = pipe_new(&pd);
    vkCmdBindPipeline(target.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    VkDescriptorBufferBindingInfoEXT descriptor_binding = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_BUFFER_BINDING_INFO_EXT,
        .address = address, .usage = VK_BUFFER_USAGE_RESOURCE_DESCRIPTOR_BUFFER_BIT_EXT | VK_BUFFER_USAGE_SAMPLER_DESCRIPTOR_BUFFER_BIT_EXT};
    vkCmdBindDescriptorBuffersEXT(target.cb, 1, &descriptor_binding);
    uint32_t index = 0; VkDeviceSize offset = 0;
    vkCmdSetDescriptorBufferOffsetsEXT(target.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, playout, 0, 1, &index, &offset);
    float push_constants[16] = {0,0,1.0f/width,1.0f/height};
    push(target.cb, push_constants);
    vkCmdDraw(target.cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(target.cb);
    finish(target.cb);
    read_image(&target.rt, &readback, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    unsigned wrong = 0, guards = 0;
    for (unsigned y = 0; y < height; ++y) for (unsigned x = 0; x < width; ++x) {
        const unsigned b = y/4*4+x/4;
        for (unsigned c = 0; c < 4; ++c) {
            float value;
            memcpy(&value, readback.map + 256 + (y*width+x)*16 + c*4, 4);
            const uint16_t bits = hdr[b%4][c];
            const unsigned e = bits >> 10 & 31, m = bits & 1023;
            const float expected = hdr_payload ? (e ? ldexpf(1+m/1024.0f, (int)e-15) : ldexpf(m/1024.0f,-14)) : ldr[b%4][c]/65535.0f;
            wrong += !isfinite(value) || value != expected;
            if (y == 0 && x%4 == 0) printf("SAMPLE block=%u channel=%u expected=%g actual=%g\n", b, c, expected, value);
        }
    }
    for (unsigned i = 0; i < 256; ++i) guards += readback.map[i] != 0xa5 || readback.map[256+width*height*16+i] != 0xa5;
    printf("astc_hdr_descriptor_probe=%s descriptor_format=%u original_format=%u payload=%s wrong=%u guard_violations=%u diagnostic_only=1 native_hdr_feature_advertised=0\n",
           wrong || guards ? "FAIL" : "PASS", descriptor_format, original_format, argv[4], wrong, guards);
    return wrong || guards ? 1 : 0;
}
