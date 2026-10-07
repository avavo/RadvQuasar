/* Device probe for the 0044 extension batch (extensions250) on the Xclipse 940.
 *
 *   vk-batch250-probe <icd.so|system|loader:path> <spv_dir> all
 *   vk-batch250-probe <icd.so|system|loader:path> <spv_dir> enable-all
 *   vk-batch250-probe system <spv_dir> wrapper
 *
 * "all" runs, on one device: NV/EXT subgroup partitioned on the GPU against a
 * CPU oracle (scalar, float with NaN/+-0, vector and bool keys, inactive lanes,
 * reduce/scans), AMD_shader_fragment_mask on a 4x MSAA image, AMD_shader_info,
 * AMD_pipeline_compiler_control, SEC_pipeline_cache_incremental_mode,
 * EXT_subpass_merge_feedback with QCOM store ops, EXT_image_tiling_control,
 * NV_dedicated_allocation(+image aliasing), the SEC/EXT submit hint structs and
 * the MSFT/IMG/NV properties. "enable-all" creates a device with every
 * advertised extension and resolves the new entry points. "wrapper" runs the
 * same checks through the Winlator Wrapper, limited to the 17 batch names its
 * registry passes (tiling control, SEC incremental/throttle, EXT partitioned,
 * IMG filter, VALVE alignment and KHR group handles are filtered there).
 * None of this is CTS.
 */
#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main
#include <math.h>

#define EXTRA_FUNCS(X) X(vkGetBufferDeviceAddress) X(vkCreateComputePipelines) X(vkCmdDispatch) \
    X(vkCreateFence) X(vkWaitForFences) X(vkDestroyFence) X(vkGetShaderInfoAMD) \
    X(vkCreatePipelineCache) X(vkGetPipelineCacheData) X(vkDestroyPipelineCache) X(vkDestroyPipeline) \
    X(vkCreateRenderPass2) X(vkDestroyRenderPass) X(vkDestroyImage) X(vkDestroyImageView) \
    X(vkDestroySampler) X(vkFreeMemory) X(vkDestroyBuffer) X(vkUnmapMemory) X(vkDestroyDevice) \
    X(vkDestroyPipelineLayout) X(vkDestroyDescriptorSetLayout) X(vkDestroyDescriptorPool)
#define EXTRA_DECL(n) static PFN_##n n;
EXTRA_FUNCS(EXTRA_DECL)
#define CHECK(c) do { if (!(c)) { printf("FAIL line=%d check=%s\n", __LINE__, #c); exit(1); } } while (0)

static unsigned checks, submissions;
static bool wrapper_mode;

static void submit_wait(VkCommandBuffer cb, const void *submit_next)
{
    VKC(vkEndCommandBuffer(cb));
    VkFenceCreateInfo fci = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence;
    VKC(vkCreateFence(dev, &fci, NULL, &fence));
    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .pNext = submit_next,
                       .commandBufferCount = 1, .pCommandBuffers = &cb};
    VKC(vkQueueSubmit(queue, 1, &si, fence));
    VKC(vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_C(5000000000)));
    vkDestroyFence(dev, fence, NULL);
    submissions++;
}

static uint32_t host_type(uint32_t bits)
{
    const VkMemoryPropertyFlags want = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    for (uint32_t i = 0; i < memprops.memoryTypeCount; i++)
        if ((bits & (1u << i)) && (memprops.memoryTypes[i].propertyFlags & want) == want) return i;
    CHECK(false);
    return 0;
}

static uint32_t any_type(uint32_t bits)
{
    for (uint32_t i = 0; i < memprops.memoryTypeCount; i++)
        if ((bits & (1u << i)) && (memprops.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)) return i;
    for (uint32_t i = 0; i < memprops.memoryTypeCount; i++)
        if (bits & (1u << i)) return i;
    CHECK(false);
    return 0;
}

static Buf bda_buf(VkDeviceSize size)
{
    Buf b = {.size = size};
    VkBufferCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size,
        .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT |
                 VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    VKC(vkCreateBuffer(dev, &ci, NULL, &b.buf));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(dev, b.buf, &req);
    VkMemoryAllocateFlagsInfo flags = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO,
                                       .flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &flags,
                               .allocationSize = req.size, .memoryTypeIndex = host_type(req.memoryTypeBits)};
    VKC(vkAllocateMemory(dev, &ai, NULL, &b.mem));
    VKC(vkBindBufferMemory(dev, b.buf, b.mem, 0));
    VKC(vkMapMemory(dev, b.mem, 0, VK_WHOLE_SIZE, 0, (void **)&b.map));
    memset(b.map, 0, size);
    return b;
}

static void buf_free(Buf b)
{
    vkUnmapMemory(dev, b.mem);
    vkDestroyBuffer(dev, b.buf, NULL);
    vkFreeMemory(dev, b.mem, NULL);
}

static VkDeviceAddress addr(Buf b)
{
    VkBufferDeviceAddressInfo info = {.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer = b.buf};
    VkDeviceAddress a = vkGetBufferDeviceAddress(dev, &info);
    CHECK(a);
    return a;
}

static VkPipeline compute_pipeline(const char *name, VkPipelineLayout layout, VkPipelineCache cache,
                                   VkPipelineCreateFlags flags)
{
    VkPipelineCompilerControlCreateInfoAMD control = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COMPILER_CONTROL_CREATE_INFO_AMD, .compilerControlFlags = 0};
    VkComputePipelineCreateInfo info = {.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .pNext = &control, .flags = flags,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT,
                  .module = shader(name), .pName = "main"},
        .layout = layout};
    VkPipeline pipeline;
    VKC(vkCreateComputePipelines(dev, cache, 1, &info, NULL, &pipeline));
    return pipeline;
}

static VkPipelineLayout push_layout(uint32_t size, VkDescriptorSetLayout set_layout)
{
    VkPushConstantRange range = {.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT, .size = size};
    VkPipelineLayoutCreateInfo info = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = set_layout ? 1 : 0, .pSetLayouts = &set_layout,
        .pushConstantRangeCount = 1, .pPushConstantRanges = &range};
    VkPipelineLayout layout;
    VKC(vkCreatePipelineLayout(dev, &info, NULL, &layout));
    return layout;
}

/* ------------------------------------------------------------------ */

static void test_properties(void)
{
    PFN_vkGetPhysicalDeviceProperties2 props2 =
        (PFN_vkGetPhysicalDeviceProperties2)gipa(inst, "vkGetPhysicalDeviceProperties2");
    PFN_vkGetPhysicalDeviceFeatures2 feats2 = (PFN_vkGetPhysicalDeviceFeatures2)gipa(inst, "vkGetPhysicalDeviceFeatures2");
    PFN_vkGetPhysicalDeviceFormatProperties2 fmt2 =
        (PFN_vkGetPhysicalDeviceFormatProperties2)gipa(inst, "vkGetPhysicalDeviceFormatProperties2");
    CHECK(props2 && feats2 && fmt2);

    VkPhysicalDeviceLayeredDriverPropertiesMSFT layered = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LAYERED_DRIVER_PROPERTIES_MSFT, .underlyingAPI = 0x7fffffff};
    VkPhysicalDeviceSubgroupProperties subgroup = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES,
                                                   .pNext = &layered};
    VkPhysicalDeviceProperties2 p = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &subgroup};
    props2(phys, &p);
    CHECK(layered.underlyingAPI == VK_LAYERED_DRIVER_UNDERLYING_API_NONE_MSFT); checks++;
    /* The Wrapper reports its own subgroup operation mask without the partitioned bit, even
     * though it lists VK_NV_shader_subgroup_partitioned; the driver underneath still accepts the
     * SPIR-V, which test_partition() runs either way. */
    const bool partitioned_bit = subgroup.supportedOperations & VK_SUBGROUP_FEATURE_PARTITIONED_BIT_NV;
    CHECK(partitioned_bit || wrapper_mode); checks++;

    VkPhysicalDeviceShaderSubgroupPartitionedFeaturesEXT part = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_SUBGROUP_PARTITIONED_FEATURES_EXT};
    VkPhysicalDevicePipelineCacheIncrementalModeFeaturesSEC inc = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_CACHE_INCREMENTAL_MODE_FEATURES_SEC, .pNext = &part};
    VkPhysicalDeviceSubpassMergeFeedbackFeaturesEXT merge = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBPASS_MERGE_FEEDBACK_FEATURES_EXT, .pNext = &inc};
    VkPhysicalDeviceImageTilingControlFeaturesEXT tiling = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_TILING_CONTROL_FEATURES_EXT, .pNext = &merge};
    VkPhysicalDeviceDedicatedAllocationImageAliasingFeaturesNV alias = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEDICATED_ALLOCATION_IMAGE_ALIASING_FEATURES_NV, .pNext = &tiling};
    VkPhysicalDeviceLinearColorAttachmentFeaturesNV linear = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LINEAR_COLOR_ATTACHMENT_FEATURES_NV, .pNext = &alias};
    VkPhysicalDeviceVertexAttributeRobustnessFeaturesEXT vattr = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_ATTRIBUTE_ROBUSTNESS_FEATURES_EXT, .pNext = &linear};
    VkPhysicalDevicePipelineLibraryGroupHandlesFeaturesKHR group = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_LIBRARY_GROUP_HANDLES_FEATURES_KHR, .pNext = &vattr};
    VkPhysicalDeviceFrameBoundaryFeaturesEXT frame = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAME_BOUNDARY_FEATURES_EXT, .pNext = &group};
    VkPhysicalDeviceThrottleHintFeaturesSEC throttle = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_THROTTLE_HINT_FEATURES_SEC, .pNext = &frame};
    VkPhysicalDeviceAmigoProfilingFeaturesSEC amigo = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_AMIGO_PROFILING_FEATURES_SEC, .pNext = &throttle};
    VkPhysicalDeviceCopyMemoryIndirectFeaturesNV copy = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COPY_MEMORY_INDIRECT_FEATURES_NV, .pNext = &amigo};
    VkPhysicalDeviceFeatures2 f = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &copy};
    feats2(phys, &f);
    const VkBool32 bits[] = {merge.subpassMergeFeedback, alias.dedicatedAllocationImageAliasing,
        linear.linearColorAttachment, vattr.vertexAttributeRobustness, frame.frameBoundary, amigo.amigoProfiling,
        copy.indirectCopy, part.shaderSubgroupPartitioned, inc.pipelineCacheIncrementalMode, tiling.imageTilingControl,
        group.pipelineLibraryGroupHandles, throttle.throttleHint};
    const unsigned checked_bits = wrapper_mode ? 7 : ARRAY_LEN(bits);
    for (unsigned i = 0; i < checked_bits; i++) { CHECK(bits[i] == VK_TRUE); checks++; }

    VkFormatProperties3 fp3 = {.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_3};
    VkFormatProperties2 fp = {.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2, .pNext = &fp3};
    fmt2(phys, VK_FORMAT_R8G8B8A8_UNORM, &fp);
    CHECK(fp3.linearTilingFeatures & VK_FORMAT_FEATURE_2_LINEAR_COLOR_ATTACHMENT_BIT_NV); checks++;
    if (!wrapper_mode) {
        CHECK(fp3.linearTilingFeatures & VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_FILTER_LINEAR_2D_BIT_IMG); checks++;
        CHECK(fp3.optimalTilingFeatures & VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_FILTER_LINEAR_2D_BIT_IMG); checks++;
    }
    CHECK(!(fp3.optimalTilingFeatures & VK_FORMAT_FEATURE_2_LINEAR_COLOR_ATTACHMENT_BIT_NV)); checks++;
    printf("properties_contract=PASS underlying_api=NONE partitioned_bit=%d subgroup_ops=0x%x features=%u format_bits=%u\n",
           partitioned_bit, subgroup.supportedOperations, checked_bits, wrapper_mode ? 2u : 4u);
}

/* ------------------------------------------------------------------ */

#define PART_N 512u

static bool lane_bit(const uint32_t b[4], uint32_t lane) { return (b[lane >> 5] >> (lane & 31)) & 1u; }

static void test_partition(VkPipeline *out_pipeline, VkPipelineLayout *out_layout)
{
    VkPipelineLayout layout = push_layout(80, VK_NULL_HANDLE);
    VkPipeline pipeline = compute_pipeline("batch250-partition.comp", layout, VK_NULL_HANDLE, 0);
    Buf key = bda_buf(PART_N * 4), act = bda_buf(PART_N * 4), val = bda_buf(PART_N * 4), fkey = bda_buf(PART_N * 4);
    Buf ballot = bda_buf(PART_N * 16), fballot = bda_buf(PART_N * 16), vballot = bda_buf(PART_N * 16);
    Buf bballot = bda_buf(PART_N * 16), vals = bda_buf(PART_N * 24), meta = bda_buf(PART_N * 12);
    uint32_t *k = (uint32_t *)key.map, *a = (uint32_t *)act.map, *v = (uint32_t *)val.map;
    float *fk = (float *)fkey.map;
    const uint32_t fbits[] = {0x00000000u, 0x80000000u, 0x3fc00000u, 0x7fc00000u, 0x7fc00001u, 0x40000000u, 0xbf800000u};
    for (uint32_t i = 0; i < PART_N; i++) {
        k[i] = rnd() % 5u;
        a[i] = (rnd() % 7u) != 0u;
        v[i] = rnd() % 1000u;
        memcpy(&fk[i], &fbits[rnd() % ARRAY_LEN(fbits)], 4);
    }
    a[0] = 1; /* lane 0 of the first subgroup always active */
    VkDeviceAddress pc[10] = {addr(key), addr(act), addr(val), addr(fkey), addr(ballot), addr(fballot),
                              addr(vballot), addr(bballot), addr(vals), addr(meta)};
    VkCommandBuffer cb = cb_begin();
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
    vkCmdPushConstants(cb, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(pc), pc);
    vkCmdDispatch(cb, PART_N / 128u, 1, 1);
    mem_barrier(cb);
    submit_wait(cb, NULL);

    const uint32_t *m = (const uint32_t *)meta.map, *o = (const uint32_t *)vals.map;
    const uint32_t (*b)[4] = (const uint32_t (*)[4])ballot.map, (*fb)[4] = (const uint32_t (*)[4])fballot.map;
    const uint32_t (*vb)[4] = (const uint32_t (*)[4])vballot.map, (*bb)[4] = (const uint32_t (*)[4])bballot.map;
    const uint32_t sg_size = m[2];
    CHECK(sg_size == 32 || sg_size == 64);
    unsigned partitions = 0, nan_lanes = 0, zero_mixed = 0, active = 0;
    for (uint32_t i = 0; i < PART_N; i++) {
        CHECK(m[i * 3 + 2] == sg_size && m[i * 3 + 1] < sg_size);
        if (!a[i]) continue;
        active++;
        uint32_t want[4] = {0}, want_f[4] = {0}, want_b[4] = {0};
        uint32_t sum = 0, inc = 0, exc = 0, mn = UINT32_MAX, imx = 0;
        float fsum = 0.0f;
        uint32_t fi_bits;
        memcpy(&fi_bits, &fk[i], 4);
        const bool nan_i = isnan(fk[i]);
        for (uint32_t j = 0; j < PART_N; j++) {
            if (!a[j] || m[j * 3] != m[i * 3]) continue;
            const uint32_t lane = m[j * 3 + 1];
            uint32_t fj_bits;
            memcpy(&fj_bits, &fk[j], 4);
            if (nan_i ? fj_bits == fi_bits : fk[j] == fk[i]) want_f[lane >> 5] |= 1u << (lane & 31);
            if ((k[j] & 1u) == (k[i] & 1u)) want_b[lane >> 5] |= 1u << (lane & 31);
            if (k[j] != k[i]) continue;
            want[lane >> 5] |= 1u << (lane & 31);
            sum += v[j]; fsum += (float)v[j];
            mn = v[j] < mn ? v[j] : mn;
            if (lane <= m[i * 3 + 1]) { inc += v[j]; imx = v[j] > imx ? v[j] : imx; }
            if (lane < m[i * 3 + 1]) exc += v[j];
            if (fk[j] == 0.0f && fj_bits != fi_bits && fk[i] == 0.0f) zero_mixed++;
        }
        nan_lanes += nan_i;
        CHECK(lane_bit(b[i], m[i * 3 + 1]));
        CHECK(!memcmp(b[i], want, 16)); checks++;
        CHECK(!memcmp(fb[i], want_f, 16)); checks++;
        CHECK(!memcmp(vb[i], want, 16)); checks++;
        CHECK(!memcmp(bb[i], want_b, 16)); checks++;
        uint32_t fsum_bits;
        memcpy(&fsum_bits, &fsum, 4);
        const uint32_t expect[6] = {sum, inc, exc, mn, imx, fsum_bits};
        for (unsigned c = 0; c < 6; c++) {
            if (o[i * 6 + c] != expect[c]) {
                printf("FAIL partition lane=%u op=%u got=%u want=%u\n", i, c, o[i * 6 + c], expect[c]);
                exit(1);
            }
            checks++;
        }
        partitions += m[i * 3 + 1] == 0;
    }
    CHECK(zero_mixed > 0 && nan_lanes > 0);
    printf("partitioned_contract=PASS lanes=%u active=%u subgroup_size=%u keys=scalar,float,uvec2,bool "
           "ops=reduce,inclusive,exclusive,min,inclusive_max,fadd nan_lanes=%u plus_minus_zero_pairs=%u wrong=0\n",
           PART_N, active, sg_size, nan_lanes, zero_mixed);
    buf_free(key); buf_free(act); buf_free(val); buf_free(fkey); buf_free(ballot); buf_free(fballot);
    buf_free(vballot); buf_free(bballot); buf_free(vals); buf_free(meta);
    (void)partitions;
    *out_pipeline = pipeline;
    *out_layout = layout;
}

/* ------------------------------------------------------------------ */

static void test_fragment_mask(void)
{
    if (!(props.limits.storageImageSampleCounts & VK_SAMPLE_COUNT_4_BIT) ||
        !(props.limits.sampledImageColorSampleCounts & VK_SAMPLE_COUNT_4_BIT)) {
        puts("fragment_mask_contract=SKIP reason=no_4x_storage");
        return;
    }
    VkImageCreateInfo ici = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
        .format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {8, 8, 1}, .mipLevels = 1, .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_4_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT};
    VkImage image;
    VKC(vkCreateImage(dev, &ici, NULL, &image));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(dev, image, &req);
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = req.size,
                               .memoryTypeIndex = any_type(req.memoryTypeBits)};
    VkDeviceMemory memory;
    VKC(vkAllocateMemory(dev, &ai, NULL, &memory));
    VKC(vkBindImageMemory(dev, image, memory, 0));
    VkImageViewCreateInfo vci = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = VK_FORMAT_R8G8B8A8_UNORM,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    VkImageView view;
    VKC(vkCreateImageView(dev, &vci, NULL, &view));
    VkSamplerCreateInfo sci = {.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    VkSampler sampler;
    VKC(vkCreateSampler(dev, &sci, NULL, &sampler));

    VkDescriptorSetLayoutBinding bindings[2] = {
        {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}};
    VkDescriptorSetLayoutCreateInfo dli = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                           .bindingCount = 2, .pBindings = bindings};
    VkDescriptorSetLayout set_layout;
    VKC(vkCreateDescriptorSetLayout(dev, &dli, NULL, &set_layout));
    VkDescriptorPoolSize sizes[2] = {{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1}, {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1}};
    VkDescriptorPoolCreateInfo dpi = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1,
                                      .poolSizeCount = 2, .pPoolSizes = sizes};
    VkDescriptorPool pool;
    VKC(vkCreateDescriptorPool(dev, &dpi, NULL, &pool));
    VkDescriptorSetAllocateInfo dsai = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
                                        .descriptorPool = pool, .descriptorSetCount = 1, .pSetLayouts = &set_layout};
    VkDescriptorSet set;
    VKC(vkAllocateDescriptorSets(dev, &dsai, &set));
    VkDescriptorImageInfo infos[2] = {{sampler, view, VK_IMAGE_LAYOUT_GENERAL}, {VK_NULL_HANDLE, view, VK_IMAGE_LAYOUT_GENERAL}};
    VkWriteDescriptorSet writes[2] = {
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .dstBinding = 0, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &infos[0]},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .dstBinding = 1, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .pImageInfo = &infos[1]}};
    vkUpdateDescriptorSets(dev, 2, writes, 0, NULL);

    VkPipelineLayout layout = push_layout(8, set_layout);
    VkPipeline fill = compute_pipeline("batch250-msfill.comp", layout, VK_NULL_HANDLE, 0);
    VkPipeline fetch = compute_pipeline("batch250-fmask.comp", layout, VK_NULL_HANDLE, 0);
    Buf out = bda_buf(64 * 4 + 64 * 4 * 16 * 2);
    memset(out.map, 0xcd, out.size);
    VkDeviceAddress out_addr = addr(out);

    VkCommandBuffer cb = cb_begin();
    VkImageMemoryBarrier to_general = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .newLayout = VK_IMAGE_LAYOUT_GENERAL, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = image,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, NULL,
                         0, NULL, 1, &to_general);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1, &set, 0, NULL);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, fill);
    vkCmdDispatch(cb, 1, 1, 1);
    mem_barrier(cb);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, fetch);
    vkCmdPushConstants(cb, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 8, &out_addr);
    vkCmdDispatch(cb, 1, 1, 1);
    mem_barrier(cb);
    submit_wait(cb, NULL);

    const uint32_t *mask = (const uint32_t *)out.map;
    const float *frag = (const float *)(out.map + 64 * 4), *txf = frag + 64 * 4 * 4;
    for (uint32_t i = 0; i < 64; i++) {
        CHECK(mask[i] == 0x76543210u); checks++;
        const uint32_t x = i % 8, y = i / 8;
        for (uint32_t s = 0; s < 4; s++) {
            const uint32_t want[4] = {s * 60 + 5, x * 7 + 1, y * 7 + 2, 200};
            for (uint32_t c = 0; c < 4; c++) {
                const float f = frag[(i * 4 + s) * 4 + c], t = txf[(i * 4 + s) * 4 + c];
                CHECK(f == t);
                CHECK(lroundf(f * 255.0f) == (long)want[c]);
                checks += 2;
            }
        }
    }
    puts("fragment_mask_contract=PASS pixels=64 samples=4 identity_mask=0x76543210 fetch_equals_texelfetch=1 wrong=0");
    vkDestroyPipeline(dev, fill, NULL); vkDestroyPipeline(dev, fetch, NULL);
    vkDestroyPipelineLayout(dev, layout, NULL);
    vkDestroyDescriptorPool(dev, pool, NULL); vkDestroyDescriptorSetLayout(dev, set_layout, NULL);
    vkDestroySampler(dev, sampler, NULL); vkDestroyImageView(dev, view, NULL);
    vkDestroyImage(dev, image, NULL); vkFreeMemory(dev, memory, NULL);
    buf_free(out);
}

/* ------------------------------------------------------------------ */

static void test_shader_info(VkPipeline pipeline, VkPipelineLayout layout)
{
    size_t size = 0;
    VKC(vkGetShaderInfoAMD(dev, pipeline, VK_SHADER_STAGE_COMPUTE_BIT, VK_SHADER_INFO_TYPE_STATISTICS_AMD, &size, NULL));
    CHECK(size == sizeof(VkShaderStatisticsInfoAMD)); checks++;
    VkShaderStatisticsInfoAMD stats;
    memset(&stats, 0, sizeof(stats));
    VKC(vkGetShaderInfoAMD(dev, pipeline, VK_SHADER_STAGE_COMPUTE_BIT, VK_SHADER_INFO_TYPE_STATISTICS_AMD, &size, &stats));
    CHECK(stats.shaderStageMask & VK_SHADER_STAGE_COMPUTE_BIT);
    CHECK(stats.resourceUsage.numUsedVgprs > 0 && stats.resourceUsage.numUsedSgprs > 0);
    CHECK(stats.numPhysicalVgprs > 0 && stats.numAvailableVgprs > 0 && stats.numAvailableSgprs > 0);
    CHECK(stats.computeWorkGroupSize[0] == 128 && stats.computeWorkGroupSize[1] == 1);
    checks += 4;

    VKC(vkGetShaderInfoAMD(dev, pipeline, VK_SHADER_STAGE_COMPUTE_BIT, VK_SHADER_INFO_TYPE_BINARY_AMD, &size, NULL));
    CHECK(size > 0 && size % 4 == 0);
    uint8_t *binary = malloc(size);
    size_t full = size;
    VKC(vkGetShaderInfoAMD(dev, pipeline, VK_SHADER_STAGE_COMPUTE_BIT, VK_SHADER_INFO_TYPE_BINARY_AMD, &size, binary));
    CHECK(size == full);
    size_t half = full / 2;
    CHECK(vkGetShaderInfoAMD(dev, pipeline, VK_SHADER_STAGE_COMPUTE_BIT, VK_SHADER_INFO_TYPE_BINARY_AMD, &half, binary) ==
          VK_INCOMPLETE && half == full / 2);
    free(binary);
    CHECK(vkGetShaderInfoAMD(dev, pipeline, VK_SHADER_STAGE_VERTEX_BIT, VK_SHADER_INFO_TYPE_STATISTICS_AMD, &size, NULL) ==
          VK_ERROR_FEATURE_NOT_PRESENT);
    checks += 4;

    VkPipeline captured = compute_pipeline("batch250-partition.comp", layout, VK_NULL_HANDLE,
                                           VK_PIPELINE_CREATE_CAPTURE_INTERNAL_REPRESENTATIONS_BIT_KHR);
    size = 0;
    VkResult r = vkGetShaderInfoAMD(dev, captured, VK_SHADER_STAGE_COMPUTE_BIT, VK_SHADER_INFO_TYPE_DISASSEMBLY_AMD,
                                    &size, NULL);
    const char *disasm_state = "not_captured";
    if (r == VK_SUCCESS) {
        char *text = malloc(size);
        VKC(vkGetShaderInfoAMD(dev, captured, VK_SHADER_STAGE_COMPUTE_BIT, VK_SHADER_INFO_TYPE_DISASSEMBLY_AMD, &size, text));
        CHECK(size > 1 && text[size - 1] == 0 && strlen(text) == size - 1);
        disasm_state = strstr(text, "s_endpgm") ? "text_with_endpgm" : "text";
        free(text);
        checks++;
    } else {
        CHECK(r == VK_ERROR_FEATURE_NOT_PRESENT);
    }
    vkDestroyPipeline(dev, captured, NULL);
    printf("shader_info_contract=PASS statistics=1 vgprs=%u sgprs=%u lds=%zu binary_bytes=%zu truncated=VK_INCOMPLETE "
           "wrong_stage=FEATURE_NOT_PRESENT disassembly=%s compiler_control=1\n",
           stats.resourceUsage.numUsedVgprs, stats.resourceUsage.numUsedSgprs, stats.resourceUsage.ldsUsageSizeInBytes,
           full, disasm_state);
}

/* ------------------------------------------------------------------ */

static uint32_t cache_count(VkPipelineCache cache, size_t *bytes)
{
    size_t size = 0;
    VKC(vkGetPipelineCacheData(dev, cache, &size, NULL));
    uint8_t *data = malloc(size);
    VKC(vkGetPipelineCacheData(dev, cache, &size, data));
    uint32_t header, count;
    memcpy(&header, data, 4);
    CHECK(header >= 32 && size >= header + 4);
    memcpy(&count, data + header, 4);
    free(data);
    if (bytes) *bytes = size;
    return count;
}

static void test_cache_incremental(void)
{
    VkPipelineCacheCreateInfo pci = {.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    VkPipelineCache cache;
    VKC(vkCreatePipelineCache(dev, &pci, NULL, &cache));
    VkPipelineLayout layout = push_layout(80, VK_NULL_HANDLE);
    VkPipeline first = compute_pipeline("batch250-partition.comp", layout, cache, 0);

    size_t size_query = 0, size_again = 0;
    VKC(vkGetPipelineCacheData(dev, cache, &size_query, NULL));
    VKC(vkGetPipelineCacheData(dev, cache, &size_again, NULL));
    CHECK(size_query == size_again); checks++; /* a size query marks nothing */
    size_t first_bytes;
    uint8_t *first_data = malloc(size_query);
    size_t got = size_query;
    VKC(vkGetPipelineCacheData(dev, cache, &got, first_data));
    uint32_t header, first_count;
    memcpy(&header, first_data, 4);
    memcpy(&first_count, first_data + header, 4);
    first_bytes = got;
    CHECK(first_count > 0); checks++;
    const uint32_t empty_count = cache_count(cache, NULL);
    CHECK(empty_count == 0); checks++;

    VkPipeline second = compute_pipeline("batch250-cache.comp", layout, cache, 0);
    const uint32_t second_count = cache_count(cache, NULL);
    CHECK(second_count > 0); checks++;
    CHECK(cache_count(cache, NULL) == 0); checks++;

    VkPipelineCacheCreateInfo reload = {.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO,
                                        .initialDataSize = first_bytes, .pInitialData = first_data};
    VkPipelineCache reloaded;
    VKC(vkCreatePipelineCache(dev, &reload, NULL, &reloaded));
    const uint32_t reloaded_count = cache_count(reloaded, NULL);
    CHECK(reloaded_count == first_count); checks++;
    VkPipeline again = compute_pipeline("batch250-partition.comp", layout, reloaded, 0);
    vkDestroyPipeline(dev, again, NULL);
    vkDestroyPipelineCache(dev, reloaded, NULL);
    free(first_data);
    vkDestroyPipeline(dev, first, NULL);
    vkDestroyPipeline(dev, second, NULL);
    vkDestroyPipelineLayout(dev, layout, NULL);
    vkDestroyPipelineCache(dev, cache, NULL);
    printf("cache_incremental_contract=PASS first_objects=%u repeat_objects=0 second_objects=%u size_query_marks=0 "
           "reload_objects=%u\n", first_count, second_count, reloaded_count);
}

/* ------------------------------------------------------------------ */

static VkRenderPass merge_pass(uint32_t subpasses, VkRenderPassCreationFeedbackInfoEXT *rp_feedback,
                               VkRenderPassSubpassFeedbackInfoEXT *sub_feedback, bool disallow_second)
{
    VkAttachmentDescription2 att = {.sType = VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2,
        .format = VK_FORMAT_R8G8B8A8_UNORM, .samples = VK_SAMPLE_COUNT_1_BIT,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_NONE_QCOM,
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED, .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference2 ref = {.sType = VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2, .attachment = 0,
        .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT};
    VkRenderPassCreationControlEXT control = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATION_CONTROL_EXT,
                                              .disallowMerging = VK_TRUE};
    VkRenderPassSubpassFeedbackCreateInfoEXT fb[2] = {
        {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_SUBPASS_FEEDBACK_CREATE_INFO_EXT, .pSubpassFeedback = &sub_feedback[0]},
        {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_SUBPASS_FEEDBACK_CREATE_INFO_EXT,
         .pNext = disallow_second ? &control : NULL, .pSubpassFeedback = &sub_feedback[1]}};
    VkSubpassDescription2 sub[2];
    for (uint32_t i = 0; i < 2; i++)
        sub[i] = (VkSubpassDescription2){.sType = VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_2, .pNext = &fb[i],
            .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS, .colorAttachmentCount = 1, .pColorAttachments = &ref};
    VkSubpassDependency2 dep = {.sType = VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2, .srcSubpass = 0, .dstSubpass = 1,
        .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT};
    VkRenderPassCreationFeedbackCreateInfoEXT rpfb = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATION_FEEDBACK_CREATE_INFO_EXT, .pRenderPassFeedback = rp_feedback};
    VkRenderPassCreateInfo2 rpci = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO_2, .pNext = &rpfb,
        .attachmentCount = 1, .pAttachments = &att, .subpassCount = subpasses, .pSubpasses = sub,
        .dependencyCount = subpasses > 1 ? 1 : 0, .pDependencies = &dep};
    VkRenderPass pass;
    VKC(vkCreateRenderPass2(dev, &rpci, NULL, &pass));
    return pass;
}

static void test_merge_feedback(void)
{
    VkRenderPassCreationFeedbackInfoEXT rp = {.postMergeSubpassCount = 99};
    VkRenderPassSubpassFeedbackInfoEXT sub[2];
    memset(sub, 0x5a, sizeof(sub));
    VkRenderPass two = merge_pass(2, &rp, sub, true);
    CHECK(rp.postMergeSubpassCount == 2);
    CHECK(sub[0].subpassMergeStatus == VK_SUBPASS_MERGE_STATUS_NOT_MERGED_UNSPECIFIED_EXT && sub[0].postMergeIndex == 0);
    CHECK(sub[1].subpassMergeStatus == VK_SUBPASS_MERGE_STATUS_DISALLOWED_EXT && sub[1].postMergeIndex == 1);
    CHECK(sub[0].description[0] && memchr(sub[0].description, 0, VK_MAX_DESCRIPTION_SIZE));
    CHECK(sub[1].description[0] && memchr(sub[1].description, 0, VK_MAX_DESCRIPTION_SIZE));
    checks += 5;
    VkRenderPassCreationFeedbackInfoEXT rp1 = {.postMergeSubpassCount = 99};
    VkRenderPassSubpassFeedbackInfoEXT one[2];
    memset(one, 0x5a, sizeof(one));
    VkRenderPass single = merge_pass(1, &rp1, one, false);
    CHECK(rp1.postMergeSubpassCount == 1 && one[0].subpassMergeStatus == VK_SUBPASS_MERGE_STATUS_NOT_MERGED_SINGLE_SUBPASS_EXT);
    checks++;
    printf("merge_feedback_contract=PASS two_subpasses=UNSPECIFIED,DISALLOWED single=SINGLE_SUBPASS "
           "store_op_none_qcom=1 description=\"%s\"\n", sub[0].description);
    vkDestroyRenderPass(dev, two, NULL);
    vkDestroyRenderPass(dev, single, NULL);
}

/* ------------------------------------------------------------------ */

static VkImage plain_image(uint32_t w, uint32_t h, const void *next, VkMemoryRequirements *req)
{
    VkImageCreateInfo ici = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .pNext = next,
        .imageType = VK_IMAGE_TYPE_2D, .format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {w, h, 1}, .mipLevels = 1,
        .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};
    VkImage image;
    VKC(vkCreateImage(dev, &ici, NULL, &image));
    vkGetImageMemoryRequirements(dev, image, req);
    return image;
}

/* Upload a pattern, read it back, compare: the layout chosen for the image must round-trip. */
static void roundtrip(VkImage image, uint32_t w, uint32_t h, uint32_t seed)
{
    const VkDeviceSize bytes = (VkDeviceSize)w * h * 4;
    Buf up = buf_new(bytes, 0), down = buf_new(bytes, 0);
    for (VkDeviceSize i = 0; i < bytes; i++) up.map[i] = (uint8_t)(i * 131u + seed * 17u + (i >> 9));
    memset(down.map, 0xee, bytes);
    VkCommandBuffer cb = cb_begin();
    VkImageMemoryBarrier b = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
        .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &b);
    VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {w, h, 1}};
    vkCmdCopyBufferToImage(cb, up.buf, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &b);
    vkCmdCopyImageToBuffer(cb, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, down.buf, 1, &region);
    mem_barrier(cb);
    submit_wait(cb, NULL);
    CHECK(!memcmp(up.map, down.map, bytes));
    checks += (unsigned)bytes;
    buf_free(up);
    buf_free(down);
}

static void test_tiling_control(void)
{
    VkImageTilingControlCreateInfoEXT min_size = {.sType = VK_STRUCTURE_TYPE_IMAGE_TILING_CONTROL_CREATE_INFO_EXT,
                                                  .tilingControl = VK_IMAGE_TILING_CONTROL_MIN_SIZE_EXT};
    VkImageTilingControlCreateInfoEXT max_perf = {.sType = VK_STRUCTURE_TYPE_IMAGE_TILING_CONTROL_CREATE_INFO_EXT,
                                                  .tilingControl = VK_IMAGE_TILING_CONTROL_MAX_PERFORMANCE_EXT};
    const uint32_t dims[3][2] = {{256, 256}, {100, 60}, {16, 16}};
    for (unsigned d = 0; d < 3; d++) {
        VkMemoryRequirements rd, rm, rp;
        VkImage def = plain_image(dims[d][0], dims[d][1], NULL, &rd);
        VkImage min = plain_image(dims[d][0], dims[d][1], &min_size, &rm);
        VkImage perf = plain_image(dims[d][0], dims[d][1], &max_perf, &rp);
        CHECK(rm.size <= rd.size && rp.size == rd.size && rp.alignment == rd.alignment);
        checks++;
        VkImage images[2] = {min, def};
        VkDeviceMemory memory[2];
        VkMemoryRequirements reqs[2] = {rm, rd};
        for (unsigned i = 0; i < 2; i++) {
            VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = reqs[i].size,
                                       .memoryTypeIndex = any_type(reqs[i].memoryTypeBits)};
            VKC(vkAllocateMemory(dev, &ai, NULL, &memory[i]));
            VKC(vkBindImageMemory(dev, images[i], memory[i], 0));
            roundtrip(images[i], dims[d][0], dims[d][1], d * 2 + i);
        }
        printf("tiling_case=%ux%u default=%llu/%llu min_size=%llu/%llu max_performance=%llu/%llu roundtrip=PASS\n",
               dims[d][0], dims[d][1], (unsigned long long)rd.size, (unsigned long long)rd.alignment,
               (unsigned long long)rm.size, (unsigned long long)rm.alignment, (unsigned long long)rp.size,
               (unsigned long long)rp.alignment);
        for (unsigned i = 0; i < 2; i++) { vkDestroyImage(dev, images[i], NULL); vkFreeMemory(dev, memory[i], NULL); }
        vkDestroyImage(dev, perf, NULL);
    }
    puts("tiling_control_contract=PASS cases=3 min_size_not_larger=1 max_performance_equals_default=1 roundtrips=6");
}

/* ------------------------------------------------------------------ */

static void test_dedicated_nv(void)
{
    VkDedicatedAllocationImageCreateInfoNV dedicated = {
        .sType = VK_STRUCTURE_TYPE_DEDICATED_ALLOCATION_IMAGE_CREATE_INFO_NV, .dedicatedAllocation = VK_TRUE};
    VkMemoryRequirements req, alias_req;
    VkImage image = plain_image(128, 128, &dedicated, &req);
    VkDedicatedAllocationMemoryAllocateInfoNV info = {
        .sType = VK_STRUCTURE_TYPE_DEDICATED_ALLOCATION_MEMORY_ALLOCATE_INFO_NV, .image = image};
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &info,
                               .allocationSize = req.size, .memoryTypeIndex = any_type(req.memoryTypeBits)};
    VkDeviceMemory memory;
    VKC(vkAllocateMemory(dev, &ai, NULL, &memory));
    VKC(vkBindImageMemory(dev, image, memory, 0));
    roundtrip(image, 128, 128, 11);
    VkImage alias = plain_image(64, 128, &dedicated, &alias_req);
    CHECK(alias_req.size <= req.size && (alias_req.memoryTypeBits & (1u << ai.memoryTypeIndex)));
    VKC(vkBindImageMemory(dev, alias, memory, 0));
    roundtrip(alias, 64, 128, 12);
    checks++;
    vkDestroyImage(dev, alias, NULL);
    vkDestroyImage(dev, image, NULL);
    vkFreeMemory(dev, memory, NULL);
    puts("dedicated_nv_contract=PASS dedicated_image=128x128 aliased_image=64x128 roundtrips=2");
}

/* ------------------------------------------------------------------ */

static void test_submit_hints(void)
{
    Buf b = buf_new(4096, 0);
    memset(b.map, 0, 4096);
    VkAmigoProfilingSubmitInfoSEC amigo = {.sType = VK_STRUCTURE_TYPE_AMIGO_PROFILING_SUBMIT_INFO_SEC,
                                           .firstDrawTimestamp = 1000, .swapBufferTimestamp = 2000};
    VkThrottleHintSubmitInfoSEC throttle = {.sType = VK_STRUCTURE_TYPE_THROTTLE_HINT_SUBMIT_INFO_SEC, .pNext = &amigo,
                                            .throttleHint = VK_THROTTLE_HINT_TYPE_HIGH_SEC};
    VkFrameBoundaryEXT frame = {.sType = VK_STRUCTURE_TYPE_FRAME_BOUNDARY_EXT,
                                .pNext = wrapper_mode ? (const void *)&amigo : (const void *)&throttle,
                                .flags = VK_FRAME_BOUNDARY_FRAME_END_BIT_EXT, .frameID = 7,
                                .bufferCount = 1, .pBuffers = &b.buf};
    for (uint32_t round = 0; round < 3; round++) {
        VkCommandBuffer cb = cb_begin();
        vkCmdFillBuffer(cb, b.buf, 0, 4096, 0x01020304u + round);
        mem_barrier(cb);
        throttle.throttleHint = (VkThrottleHintTypeSEC)round;
        frame.frameID = 7 + round;
        submit_wait(cb, &frame);
        for (uint32_t i = 0; i < 1024; i++) { CHECK(((uint32_t *)b.map)[i] == 0x01020304u + round); }
        checks += 1024;
    }
    buf_free(b);
    printf("submit_hints_contract=PASS frame_boundary=1 throttle_hint=%s amigo_profiling=1 submits=3\n",
           wrapper_mode ? "not_enabled" : "DEFAULT,LOW,HIGH");
}

/* ------------------------------------------------------------------ */

static int enable_all(const char *driver)
{
    const bool system = !strcmp(driver, "system") || !strncmp(driver, "loader:", 7);
    void *lib = dlopen(!strncmp(driver, "loader:", 7) ? driver + 7 : system ? "libvulkan.so" : driver, RTLD_NOW | RTLD_LOCAL);
    CHECK(lib);
    gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, system ? "vkGetInstanceProcAddr" : "vk_icdGetInstanceProcAddr");
    CHECK(gipa);
    PFN_vkCreateInstance create_instance = (PFN_vkCreateInstance)gipa(NULL, "vkCreateInstance");
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "quasar-batch250",
                             .apiVersion = VK_API_VERSION_1_3};
    VkInstanceCreateInfo ici = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app};
    VKC(create_instance(&ici, NULL, &inst));
    PFN_vkEnumeratePhysicalDevices enum_phys = (PFN_vkEnumeratePhysicalDevices)gipa(inst, "vkEnumeratePhysicalDevices");
    PFN_vkEnumerateDeviceExtensionProperties enum_ext =
        (PFN_vkEnumerateDeviceExtensionProperties)gipa(inst, "vkEnumerateDeviceExtensionProperties");
    PFN_vkCreateDevice create_device = (PFN_vkCreateDevice)gipa(inst, "vkCreateDevice");
    PFN_vkGetDeviceProcAddr gdpa = (PFN_vkGetDeviceProcAddr)gipa(inst, "vkGetDeviceProcAddr");
    PFN_vkDestroyDevice destroy_device = (PFN_vkDestroyDevice)gipa(inst, "vkDestroyDevice");
    CHECK(enum_phys && enum_ext && create_device && gdpa && destroy_device);
    uint32_t n = 1;
    VkResult r = enum_phys(inst, &n, &phys);
    CHECK((r == VK_SUCCESS || r == VK_INCOMPLETE) && n == 1);
    uint32_t count = 0;
    VKC(enum_ext(phys, NULL, &count, NULL));
    VkExtensionProperties *ext = calloc(count, sizeof(*ext));
    VKC(enum_ext(phys, NULL, &count, ext));
    const char **names = calloc(count, sizeof(*names));
    uint32_t enabled = 0;
    for (uint32_t i = 0; i < count; i++)
        if (strcmp(ext[i].extensionName, "VK_ANDROID_native_buffer")) names[enabled++] = ext[i].extensionName;
    const float prio = 1.0f;
    VkDeviceQueueCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = 0,
                                  .queueCount = 1, .pQueuePriorities = &prio};
    VkDeviceCreateInfo dci = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1,
                              .pQueueCreateInfos = &qi, .enabledExtensionCount = enabled, .ppEnabledExtensionNames = names};
    VKC(create_device(phys, &dci, NULL, &dev));
    const char *entry[] = {"vkGetShaderInfoAMD", "vkCmdCopyMemoryIndirectNV", "vkCmdCopyMemoryToImageIndirectNV",
                           "vkCmdDebugMarkerBeginEXT", "vkGetPipelinePropertiesEXT",
                           "vkGetDescriptorSetHostMappingVALVE", "vkGetDescriptorSetLayoutHostMappingInfoVALVE"};
    for (unsigned i = 0; i < ARRAY_LEN(entry); i++) {
        if (!gdpa(dev, entry[i])) { printf("FAIL entry point missing %s\n", entry[i]); return 1; }
        checks++;
    }
    destroy_device(dev, NULL);
    printf("batch250_probe=PASS mode=enable-all advertised=%u enabled=%u entry_points=%u gpu_submits=0\n",
           count, enabled, (unsigned)ARRAY_LEN(entry));
    return 0;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 4 || (strcmp(argv[3], "all") && strcmp(argv[3], "enable-all") && strcmp(argv[3], "wrapper"))) {
        puts("usage: vk-batch250-probe <icd.so|system|loader:path> <spv_dir> <all|enable-all|wrapper>");
        return 2;
    }
    if (!strcmp(argv[3], "enable-all")) return enable_all(argv[1]);
    wrapper_mode = !strcmp(argv[3], "wrapper");
    spv_dir = argv[2];
    probe_api_version = VK_API_VERSION_1_2;
    feats.shaderStorageImageMultisample = VK_TRUE;
    const char *extensions[] = {
        VK_NV_SHADER_SUBGROUP_PARTITIONED_EXTENSION_NAME, VK_EXT_SHADER_SUBGROUP_PARTITIONED_EXTENSION_NAME,
        VK_AMD_SHADER_FRAGMENT_MASK_EXTENSION_NAME, VK_AMD_SHADER_INFO_EXTENSION_NAME,
        VK_AMD_PIPELINE_COMPILER_CONTROL_EXTENSION_NAME, VK_SEC_PIPELINE_CACHE_INCREMENTAL_MODE_EXTENSION_NAME,
        VK_EXT_SUBPASS_MERGE_FEEDBACK_EXTENSION_NAME, VK_QCOM_RENDER_PASS_STORE_OPS_EXTENSION_NAME,
        VK_EXT_IMAGE_TILING_CONTROL_EXTENSION_NAME, VK_NV_DEDICATED_ALLOCATION_EXTENSION_NAME,
        VK_NV_DEDICATED_ALLOCATION_IMAGE_ALIASING_EXTENSION_NAME, VK_SEC_AMIGO_PROFILING_EXTENSION_NAME,
        VK_SEC_THROTTLE_HINT_EXTENSION_NAME, VK_EXT_FRAME_BOUNDARY_EXTENSION_NAME,
        VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME, VK_MSFT_LAYERED_DRIVER_EXTENSION_NAME,
        VK_IMG_FILTER_LINEAR_2D_EXTENSION_NAME, VK_NV_LINEAR_COLOR_ATTACHMENT_EXTENSION_NAME,
        VK_AMD_RASTERIZATION_ORDER_EXTENSION_NAME, VK_EXT_VERTEX_ATTRIBUTE_ROBUSTNESS_EXTENSION_NAME};
    VkPhysicalDevicePipelineExecutablePropertiesFeaturesKHR executable = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_EXECUTABLE_PROPERTIES_FEATURES_KHR, .pipelineExecutableInfo = VK_TRUE};
    VkPhysicalDeviceFrameBoundaryFeaturesEXT frame = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAME_BOUNDARY_FEATURES_EXT, .pNext = &executable, .frameBoundary = VK_TRUE};
    VkPhysicalDeviceThrottleHintFeaturesSEC throttle = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_THROTTLE_HINT_FEATURES_SEC, .pNext = &frame, .throttleHint = VK_TRUE};
    VkPhysicalDeviceAmigoProfilingFeaturesSEC amigo = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_AMIGO_PROFILING_FEATURES_SEC, .pNext = &throttle, .amigoProfiling = VK_TRUE};
    VkPhysicalDeviceDedicatedAllocationImageAliasingFeaturesNV alias = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEDICATED_ALLOCATION_IMAGE_ALIASING_FEATURES_NV, .pNext = &amigo,
        .dedicatedAllocationImageAliasing = VK_TRUE};
    VkPhysicalDeviceImageTilingControlFeaturesEXT tiling = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_TILING_CONTROL_FEATURES_EXT, .pNext = &alias, .imageTilingControl = VK_TRUE};
    VkPhysicalDeviceSubpassMergeFeedbackFeaturesEXT merge = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBPASS_MERGE_FEEDBACK_FEATURES_EXT, .pNext = &tiling,
        .subpassMergeFeedback = VK_TRUE};
    VkPhysicalDevicePipelineCacheIncrementalModeFeaturesSEC incremental = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_CACHE_INCREMENTAL_MODE_FEATURES_SEC, .pNext = &merge,
        .pipelineCacheIncrementalMode = VK_TRUE};
    VkPhysicalDeviceShaderSubgroupPartitionedFeaturesEXT partitioned = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_SUBGROUP_PARTITIONED_FEATURES_EXT, .pNext = &incremental,
        .shaderSubgroupPartitioned = VK_TRUE};
    VkPhysicalDeviceVulkan12Features v12 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
        .pNext = &partitioned, .bufferDeviceAddress = VK_TRUE, .scalarBlockLayout = VK_TRUE};
    /* The Wrapper's registry does not know the filtered names, so it neither lists nor accepts them. */
    const char *wrapper_extensions[] = {
        VK_NV_SHADER_SUBGROUP_PARTITIONED_EXTENSION_NAME, VK_AMD_SHADER_FRAGMENT_MASK_EXTENSION_NAME,
        VK_AMD_SHADER_INFO_EXTENSION_NAME, VK_AMD_PIPELINE_COMPILER_CONTROL_EXTENSION_NAME,
        VK_EXT_SUBPASS_MERGE_FEEDBACK_EXTENSION_NAME, VK_QCOM_RENDER_PASS_STORE_OPS_EXTENSION_NAME,
        VK_NV_DEDICATED_ALLOCATION_EXTENSION_NAME, VK_NV_DEDICATED_ALLOCATION_IMAGE_ALIASING_EXTENSION_NAME,
        VK_SEC_AMIGO_PROFILING_EXTENSION_NAME, VK_EXT_FRAME_BOUNDARY_EXTENSION_NAME,
        VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME, VK_MSFT_LAYERED_DRIVER_EXTENSION_NAME,
        VK_NV_LINEAR_COLOR_ATTACHMENT_EXTENSION_NAME, VK_AMD_RASTERIZATION_ORDER_EXTENSION_NAME,
        VK_EXT_VERTEX_ATTRIBUTE_ROBUSTNESS_EXTENSION_NAME};
    if (wrapper_mode) {
        frame.pNext = &executable;
        amigo.pNext = &frame;
        alias.pNext = &amigo;
        merge.pNext = &alias;
        v12.pNext = &merge;
    }
    probe_device_extensions = wrapper_mode ? wrapper_extensions : extensions;
    probe_device_extension_count = wrapper_mode ? ARRAY_LEN(wrapper_extensions) : ARRAY_LEN(extensions);
    probe_device_features = &v12;
    init_vulkan(argv[1]);
#define EXTRA_LOAD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); CHECK(n);
    EXTRA_FUNCS(EXTRA_LOAD)

    test_properties();
    VkPipeline partition;
    VkPipelineLayout partition_layout;
    test_partition(&partition, &partition_layout);
    test_shader_info(partition, partition_layout);
    vkDestroyPipeline(dev, partition, NULL);
    vkDestroyPipelineLayout(dev, partition_layout, NULL);
    test_fragment_mask();
    if (!wrapper_mode) test_cache_incremental();
    test_merge_feedback();
    if (!wrapper_mode) test_tiling_control();
    test_dedicated_nv();
    test_submit_hints();
    vkDestroyDevice(dev, NULL);
    printf("batch250_probe=PASS mode=%s checks=%u gpu_submits=%u wrong=0 guard_violations=0 game_tested=0\n",
           argv[3], checks, submissions);
    return 0;
}
