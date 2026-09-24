/* P6.9 axis D: same OS process, same VkInstance/VkPhysicalDevice, but a
 * BRAND NEW VkDevice (hence a brand new AMDGPU kernel context, a new
 * ctx_id) on every iteration, immediately torn down before the next one is
 * created. Neither P6.7 nor P6.8 tested this: their "fresh process" runs
 * recreate the kernel context AND the OS process together, and their
 * "repeat" runs (QUASAR_REPEAT_COUNT / QUASAR_REPEAT_NEW_CB in
 * vk-triangle-offscreen.c) keep both the process and the VkDevice/context
 * alive throughout. This tool isolates the one variable those two didn't:
 * does a fresh kernel context, alone, change the fs_invocations outcome?
 *
 * Deliberately a separate binary rather than a mode bolted onto
 * vk-triangle-offscreen.c: that harness anchors the P6.3/P6.5/P6.6
 * regression checks and a dozen existing diagnostic modes, all sharing one
 * VkDevice created once in main(). Threading per-iteration device teardown
 * through that would touch every one of those paths for a question only
 * this new axis needs answered.
 *
 * Same geometry, format and triangle as vk-triangle-offscreen.c so
 * fs_invocations distributions are directly comparable to the P6.7/P6.8
 * baselines (206/186/312/0 bad, 1152 good).
 */
#define VK_NO_PROTOTYPES
#include <dlfcn.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

enum { WIDTH = 64, HEIGHT = 64, GUARD_BYTES = 256 };
static PFN_vkGetInstanceProcAddr gipa;
#define IFN(inst, name) ((PFN_##name)gipa((inst), #name))

static const char *rname(VkResult r)
{
    switch (r) {
    case VK_SUCCESS: return "VK_SUCCESS";
    case VK_TIMEOUT: return "VK_TIMEOUT";
    case VK_ERROR_OUT_OF_HOST_MEMORY: return "OUT_OF_HOST_MEMORY";
    case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "OUT_OF_DEVICE_MEMORY";
    case VK_ERROR_INITIALIZATION_FAILED: return "INITIALIZATION_FAILED";
    case VK_ERROR_DEVICE_LOST: return "DEVICE_LOST";
    default: return "OTHER";
    }
}

#define CHECK(expr, what)                                                        \
    do {                                                                         \
        VkResult _r = (expr);                                                    \
        printf("%s=%s\n", (what), rname(_r));                                  \
        if (_r != VK_SUCCESS) return 1;                                          \
    } while (0)

static uint32_t *read_spirv(const char *path, size_t *bytes)
{
    FILE *f = fopen(path, "rb");
    uint32_t *w;
    long n;
    if (!f) { printf("spirv_open=FAIL path=%s\n", path); return NULL; }
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n <= 0 || (n & 3)) { fclose(f); return NULL; }
    w = malloc((size_t)n);
    if (!w || fread(w, 1, (size_t)n, f) != (size_t)n) {
        free(w); fclose(f); return NULL;
    }
    fclose(f); *bytes = (size_t)n; return w;
}

static int memory_type(const VkPhysicalDeviceMemoryProperties *mp,
                       uint32_t bits, VkMemoryPropertyFlags required,
                       VkMemoryPropertyFlags preferred)
{
    int fallback = -1;
    for (uint32_t i = 0; i < mp->memoryTypeCount; i++) {
        const VkMemoryPropertyFlags f = mp->memoryTypes[i].propertyFlags;
        if (!(bits & (1u << i)) || (f & required) != required) continue;
        if ((f & preferred) == preferred) return (int)i;
        if (fallback < 0) fallback = (int)i;
    }
    return fallback;
}

static float edge(float ax, float ay, float bx, float by, float px, float py)
{
    return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}

/* One full VkDevice lifetime: create, draw the triangle once, read back,
 * destroy. Returns 0 on a clean PASS-shaped result (regardless of whether
 * fs_invocations matched 1152 -- that verdict is for the caller/log reader,
 * not this function) and non-zero only on a hard Vulkan/setup failure. */
static int run_iteration(VkInstance inst, VkPhysicalDevice phys,
                         const VkPhysicalDeviceMemoryProperties *mp,
                         int graphics_family, const float *vertices,
                         const uint32_t *vs_code, size_t vs_bytes,
                         const uint32_t *fs_code, size_t fs_bytes,
                         unsigned iter, unsigned total, bool *out_image_ok,
                         uint64_t *out_fs_invocations)
{
    const VkDeviceSize pixel_bytes = WIDTH * HEIGHT * 4u;
    const VkDeviceSize readback_bytes = pixel_bytes + 2u * GUARD_BYTES;
    VkDevice dev = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    VkQueryPool query_pool = VK_NULL_HANDLE;
    VkBuffer vb = VK_NULL_HANDLE, readback = VK_NULL_HANDLE;
    VkDeviceMemory vb_mem = VK_NULL_HANDLE, readback_mem = VK_NULL_HANDLE,
                   image_mem = VK_NULL_HANDLE;
    VkImage image = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkRenderPass render_pass = VK_NULL_HANDLE;
    VkFramebuffer framebuffer = VK_NULL_HANDLE;
    VkPipelineLayout pipeline_layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkShaderModule vs = VK_NULL_HANDLE, fs = VK_NULL_HANDLE;
    VkCommandPool command_pool = VK_NULL_HANDLE;
    VkCommandBuffer cb = VK_NULL_HANDLE;
    VkMemoryRequirements req;
    void *mapped = NULL;
    int type;

    *out_image_ok = false;
    *out_fs_invocations = 0;

    {
        const float priority = 1.0f;
        VkPhysicalDeviceFeatures available, enabled = {0};
        IFN(inst, vkGetPhysicalDeviceFeatures)(phys, &available);
        if (!available.pipelineStatisticsQuery) {
            printf("iter=%u pipeline_statistics_query=UNSUPPORTED\n", iter);
            return 1;
        }
        enabled.pipelineStatisticsQuery = VK_TRUE;
        VkDeviceQueueCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                                      .queueFamilyIndex = (uint32_t)graphics_family,
                                      .queueCount = 1, .pQueuePriorities = &priority};
        VkDeviceCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                                 .queueCreateInfoCount = 1, .pQueueCreateInfos = &qi,
                                 .pEnabledFeatures = &enabled};
        CHECK(IFN(inst, vkCreateDevice)(phys, &ci, NULL, &dev), "vkCreateDevice");
    }

    PFN_vkGetDeviceProcAddr gdpa = IFN(inst, vkGetDeviceProcAddr);
#define DFN(name) ((PFN_##name)gdpa(dev, #name))

    DFN(vkGetDeviceQueue)(dev, (uint32_t)graphics_family, 0, &queue);

    {
        VkQueryPoolCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
            .queryType = VK_QUERY_TYPE_PIPELINE_STATISTICS, .queryCount = 1,
            .pipelineStatistics = VK_QUERY_PIPELINE_STATISTIC_INPUT_ASSEMBLY_VERTICES_BIT |
                                  VK_QUERY_PIPELINE_STATISTIC_VERTEX_SHADER_INVOCATIONS_BIT |
                                  VK_QUERY_PIPELINE_STATISTIC_CLIPPING_INVOCATIONS_BIT |
                                  VK_QUERY_PIPELINE_STATISTIC_CLIPPING_PRIMITIVES_BIT |
                                  VK_QUERY_PIPELINE_STATISTIC_FRAGMENT_SHADER_INVOCATIONS_BIT};
        CHECK(DFN(vkCreateQueryPool)(dev, &qi, NULL, &query_pool), "vkCreateQueryPool(stats)");
    }

    {
        VkBufferCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                                 .size = 6u * sizeof(float),
                                 .usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                 .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
        CHECK(DFN(vkCreateBuffer)(dev, &ci, NULL, &vb), "vkCreateBuffer(vertex)");
        DFN(vkGetBufferMemoryRequirements)(dev, vb, &req);
        type = memory_type(mp, req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
                           VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        if (type < 0) return 1;
        VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                   .allocationSize = req.size, .memoryTypeIndex = (uint32_t)type};
        CHECK(DFN(vkAllocateMemory)(dev, &ai, NULL, &vb_mem), "vkAllocateMemory(vertex)");
        CHECK(DFN(vkBindBufferMemory)(dev, vb, vb_mem, 0), "vkBindBufferMemory(vertex)");
        CHECK(DFN(vkMapMemory)(dev, vb_mem, 0, 6u * sizeof(float), 0, &mapped),
              "vkMapMemory(vertex)");
        memcpy(mapped, vertices, 6u * sizeof(float));
        DFN(vkUnmapMemory)(dev, vb_mem);
    }

    {
        VkBufferCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                                 .size = readback_bytes,
                                 .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                 .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
        CHECK(DFN(vkCreateBuffer)(dev, &ci, NULL, &readback), "vkCreateBuffer(readback)");
        DFN(vkGetBufferMemoryRequirements)(dev, readback, &req);
        type = memory_type(mp, req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
                           VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        if (type < 0) return 1;
        VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                   .allocationSize = req.size, .memoryTypeIndex = (uint32_t)type};
        CHECK(DFN(vkAllocateMemory)(dev, &ai, NULL, &readback_mem), "vkAllocateMemory(readback)");
        CHECK(DFN(vkBindBufferMemory)(dev, readback, readback_mem, 0), "vkBindBufferMemory(readback)");
        CHECK(DFN(vkMapMemory)(dev, readback_mem, 0, readback_bytes, 0, &mapped),
              "vkMapMemory(readback-seed)");
        memset(mapped, 0xcd, (size_t)readback_bytes);
        DFN(vkUnmapMemory)(dev, readback_mem);
    }

    {
        VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .imageType = VK_IMAGE_TYPE_2D, .format = VK_FORMAT_R8G8B8A8_UNORM,
            .extent = {WIDTH, HEIGHT, 1}, .mipLevels = 1, .arrayLayers = 1,
            .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
            .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
        CHECK(DFN(vkCreateImage)(dev, &ci, NULL, &image), "vkCreateImage(color)");
        DFN(vkGetImageMemoryRequirements)(dev, image, &req);
        type = memory_type(mp, req.memoryTypeBits, 0, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (type < 0) return 1;
        VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                   .allocationSize = req.size, .memoryTypeIndex = (uint32_t)type};
        CHECK(DFN(vkAllocateMemory)(dev, &ai, NULL, &image_mem), "vkAllocateMemory(color)");
        CHECK(DFN(vkBindImageMemory)(dev, image, image_mem, 0), "vkBindImageMemory(color)");
        VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = image, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = VK_FORMAT_R8G8B8A8_UNORM,
            .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
        CHECK(DFN(vkCreateImageView)(dev, &vi, NULL, &view), "vkCreateImageView");
    }

    {
        VkAttachmentDescription attachment = {
            .format = VK_FORMAT_R8G8B8A8_UNORM, .samples = VK_SAMPLE_COUNT_1_BIT,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
            .initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        VkAttachmentReference ref = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        VkSubpassDescription sub = {.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    .colorAttachmentCount = 1, .pColorAttachments = &ref};
        VkRenderPassCreateInfo rp = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
                                     .attachmentCount = 1, .pAttachments = &attachment,
                                     .subpassCount = 1, .pSubpasses = &sub};
        CHECK(DFN(vkCreateRenderPass)(dev, &rp, NULL, &render_pass), "vkCreateRenderPass");
        VkFramebufferCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            .renderPass = render_pass, .attachmentCount = 1, .pAttachments = &view,
            .width = WIDTH, .height = HEIGHT, .layers = 1};
        CHECK(DFN(vkCreateFramebuffer)(dev, &fi, NULL, &framebuffer), "vkCreateFramebuffer");
    }

    {
        VkShaderModuleCreateInfo sm = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        sm.codeSize = vs_bytes; sm.pCode = vs_code;
        CHECK(DFN(vkCreateShaderModule)(dev, &sm, NULL, &vs), "vkCreateShaderModule(VS)");
        sm.codeSize = fs_bytes; sm.pCode = fs_code;
        CHECK(DFN(vkCreateShaderModule)(dev, &sm, NULL, &fs), "vkCreateShaderModule(FS)");
        VkPipelineLayoutCreateInfo li = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        CHECK(DFN(vkCreatePipelineLayout)(dev, &li, NULL, &pipeline_layout), "vkCreatePipelineLayout");

        VkPipelineShaderStageCreateInfo stages[2] = {
            {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
             .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = vs, .pName = "main"},
            {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
             .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = fs, .pName = "main"},
        };
        VkVertexInputBindingDescription binding = {0, 2u * sizeof(float), VK_VERTEX_INPUT_RATE_VERTEX};
        VkVertexInputAttributeDescription attribute = {0, 0, VK_FORMAT_R32G32_SFLOAT, 0};
        VkPipelineVertexInputStateCreateInfo vertex = {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
            .vertexBindingDescriptionCount = 1, .pVertexBindingDescriptions = &binding,
            .vertexAttributeDescriptionCount = 1, .pVertexAttributeDescriptions = &attribute};
        VkPipelineInputAssemblyStateCreateInfo ia = {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
            .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
        VkViewport viewport = {0, 0, WIDTH, HEIGHT, 0, 1};
        VkRect2D scissor = {{0, 0}, {WIDTH, HEIGHT}};
        VkPipelineViewportStateCreateInfo vp = {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
            .viewportCount = 1, .pViewports = &viewport, .scissorCount = 1, .pScissors = &scissor};
        VkPipelineRasterizationStateCreateInfo rs = {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
            .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE,
            .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE, .lineWidth = 1.0f};
        VkPipelineMultisampleStateCreateInfo ms = {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
            .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
        VkPipelineColorBlendAttachmentState ba = {
            .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                              VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT};
        VkPipelineColorBlendStateCreateInfo blend = {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
            .attachmentCount = 1, .pAttachments = &ba};
        VkGraphicsPipelineCreateInfo gp = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
            .stageCount = 2, .pStages = stages, .pVertexInputState = &vertex,
            .pInputAssemblyState = &ia, .pViewportState = &vp, .pRasterizationState = &rs,
            .pMultisampleState = &ms, .pColorBlendState = &blend, .layout = pipeline_layout,
            .renderPass = render_pass, .subpass = 0};
        CHECK(DFN(vkCreateGraphicsPipelines)(dev, VK_NULL_HANDLE, 1, &gp, NULL, &pipeline),
              "vkCreateGraphicsPipelines");
    }

    {
        VkCommandPoolCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                                      .queueFamilyIndex = (uint32_t)graphics_family};
        CHECK(DFN(vkCreateCommandPool)(dev, &pi, NULL, &command_pool), "vkCreateCommandPool");
        VkCommandBufferAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            .commandPool = command_pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
            .commandBufferCount = 1};
        CHECK(DFN(vkAllocateCommandBuffers)(dev, &ai, &cb), "vkAllocateCommandBuffers");
        VkCommandBufferBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
        CHECK(DFN(vkBeginCommandBuffer)(cb, &bi), "vkBeginCommandBuffer");
        DFN(vkCmdResetQueryPool)(cb, query_pool, 0, 1);
        DFN(vkCmdBeginQuery)(cb, query_pool, 0, 0);
        VkImageMemoryBarrier to_color = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
            .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, .newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = image, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
        DFN(vkCmdPipelineBarrier)(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, 0, NULL, 0, NULL, 1, &to_color);
        VkClearValue clear = {.color = {{0.0f, 0.0f, 0.0f, 1.0f}}};
        VkRenderPassBeginInfo rbi = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
            .renderPass = render_pass, .framebuffer = framebuffer,
            .renderArea = {{0, 0}, {WIDTH, HEIGHT}}, .clearValueCount = 1, .pClearValues = &clear};
        DFN(vkCmdBeginRenderPass)(cb, &rbi, VK_SUBPASS_CONTENTS_INLINE);
        DFN(vkCmdBindPipeline)(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        {
            VkDeviceSize offset = 0;
            DFN(vkCmdBindVertexBuffers)(cb, 0, 1, &vb, &offset);
        }
        DFN(vkCmdDraw)(cb, 3, 1, 0, 0);
        DFN(vkCmdEndRenderPass)(cb);
        DFN(vkCmdEndQuery)(cb, query_pool, 0);
        VkImageMemoryBarrier to_copy = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT,
            .oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = image, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
        DFN(vkCmdPipelineBarrier)(cb, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &to_copy);
        VkBufferImageCopy copy = {.bufferOffset = GUARD_BYTES,
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {WIDTH, HEIGHT, 1}};
        DFN(vkCmdCopyImageToBuffer)(cb, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback, 1, &copy);
        DFN(vkCmdFillBuffer)(cb, readback, 0, 4, 0x12345678u);
        VkBufferMemoryBarrier host = {.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,
            .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .buffer = readback, .offset = 0, .size = readback_bytes};
        DFN(vkCmdPipelineBarrier)(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
            0, 0, NULL, 1, &host, 0, NULL);
        CHECK(DFN(vkEndCommandBuffer)(cb), "vkEndCommandBuffer");
    }

    {
        VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                               .commandBufferCount = 1, .pCommandBuffers = &cb};
        CHECK(DFN(vkQueueSubmit)(queue, 1, &submit, VK_NULL_HANDLE), "vkQueueSubmit");
        CHECK(DFN(vkQueueWaitIdle)(queue), "vkQueueWaitIdle");
    }

    {
        uint64_t stats[5] = {0};
        CHECK(DFN(vkGetQueryPoolResults)(dev, query_pool, 0, 1, sizeof(stats), stats,
              sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT),
              "vkGetQueryPoolResults(stats)");
        *out_fs_invocations = stats[4];
        printf("iter=%u of %u ctx_mode=new_device pipeline_stats ia_vertices=%llu "
               "vs_invocations=%llu clip_invocations=%llu clip_primitives=%llu fs_invocations=%llu\n",
               iter, total, (unsigned long long)stats[0], (unsigned long long)stats[1],
               (unsigned long long)stats[2], (unsigned long long)stats[3],
               (unsigned long long)stats[4]);
    }

    {
        unsigned red = 0, black = 0, wrong = 0, guards = 0;
        uint8_t *pixels;
        uint32_t status_word;
        CHECK(DFN(vkMapMemory)(dev, readback_mem, 0, readback_bytes, 0, &mapped),
              "vkMapMemory(readback)");
        pixels = (uint8_t *)mapped;
        memcpy(&status_word, pixels, 4);
        for (unsigned i = 4; i < GUARD_BYTES; i++) if (pixels[i] != 0xcd) guards++;
        for (unsigned i = 0; i < GUARD_BYTES; i++)
            if (pixels[GUARD_BYTES + pixel_bytes + i] != 0xcd) guards++;
        for (unsigned y = 0; y < HEIGHT; y++) {
            for (unsigned x = 0; x < WIDTH; x++) {
                const float px = (float)x + 0.5f, py = (float)y + 0.5f;
                const bool inside = edge(8, 8, 56, 8, px, py) > 0.0f &&
                                    edge(56, 8, 32, 56, px, py) > 0.0f &&
                                    edge(32, 56, 8, 8, px, py) > 0.0f;
                const uint8_t want[4] = {inside ? 255u : 0u, 0u, 0u, 255u};
                const uint8_t *got = pixels + GUARD_BYTES + 4u * (y * WIDTH + x);
                if (got[0] == 255u && got[1] == 0 && got[2] == 0 && got[3] == 255u) red++;
                if (got[0] == 0 && got[1] == 0 && got[2] == 0 && got[3] == 255u) black++;
                if (memcmp(got, want, 4)) wrong++;
            }
        }
        DFN(vkUnmapMemory)(dev, readback_mem);
        printf("iter=%u of %u ctx_mode=new_device framebuffer_readback red_pixels=%u "
               "black_pixels=%u wrong_pixels=%u guard_violations=%u status_word=0x%08x\n",
               iter, total, red, black, wrong, guards, status_word);
        *out_image_ok = (wrong == 0 && guards == 0 && status_word == 0x12345678u);
        printf("iter_result=%s iter=%u of %u\n", *out_image_ok ? "PASS" : "FAIL", iter, total);
    }

    DFN(vkDestroyPipeline)(dev, pipeline, NULL);
    DFN(vkDestroyPipelineLayout)(dev, pipeline_layout, NULL);
    DFN(vkDestroyShaderModule)(dev, fs, NULL);
    DFN(vkDestroyShaderModule)(dev, vs, NULL);
    DFN(vkDestroyFramebuffer)(dev, framebuffer, NULL);
    DFN(vkDestroyRenderPass)(dev, render_pass, NULL);
    DFN(vkDestroyImageView)(dev, view, NULL);
    DFN(vkDestroyImage)(dev, image, NULL);
    DFN(vkFreeMemory)(dev, image_mem, NULL);
    DFN(vkDestroyBuffer)(dev, readback, NULL);
    DFN(vkFreeMemory)(dev, readback_mem, NULL);
    DFN(vkDestroyBuffer)(dev, vb, NULL);
    DFN(vkFreeMemory)(dev, vb_mem, NULL);
    DFN(vkDestroyQueryPool)(dev, query_pool, NULL);
    DFN(vkDestroyCommandPool)(dev, command_pool, NULL);
    DFN(vkDestroyDevice)(dev, NULL);
#undef DFN
    return 0;
}

int main(int argc, char **argv)
{
    static const float vertices_tri[6] = {
        -0.75f, -0.75f,  0.75f, -0.75f,  0.0f, 0.75f,
    };
    size_t vs_bytes = 0, fs_bytes = 0;
    uint32_t *vs_code, *fs_code;
    void *lib;
    bool system_loader;
    VkInstance inst = VK_NULL_HANDLE;
    VkPhysicalDevice phys = VK_NULL_HANDLE;
    VkPhysicalDeviceMemoryProperties mp;
    uint32_t physical_count = 1, family_count = 0;
    int graphics_family = -1;
    unsigned total, pass_count = 0;
    uint64_t fs_hist_1152 = 0;

    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 5) {
        printf("usage: vk-triangle-context-matrix <icd.so|system> <vs.spv> <fs.spv> <iterations>\n");
        return 2;
    }
    total = (unsigned)strtoul(argv[4], NULL, 10);
    if (total < 1 || total > 100) {
        printf("iterations=INVALID value=%s\n", argv[4]);
        return 2;
    }
    vs_code = read_spirv(argv[2], &vs_bytes);
    fs_code = read_spirv(argv[3], &fs_bytes);
    if (!vs_code || !fs_code) return 1;
    printf("triangle_target=%ux%u format=RGBA8 vs_bytes=%zu fs_bytes=%zu matrix_axis=D "
           "desc=same_process_same_instance_new_device_per_iter\n",
           WIDTH, HEIGHT, vs_bytes, fs_bytes);

    system_loader = strcmp(argv[1], "system") == 0;
    lib = dlopen(system_loader ? "libvulkan.so" : argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        printf("%s_dlopen=FAIL error=%s\n", system_loader ? "loader" : "icd", dlerror());
        return 1;
    }
    gipa = (PFN_vkGetInstanceProcAddr)dlsym(
        lib, system_loader ? "vkGetInstanceProcAddr" : "vk_icdGetInstanceProcAddr");
    if (!gipa) {
        printf("%s_entry=FAIL\n", system_loader ? "loader" : "icd");
        return 1;
    }
    printf("%s_dlopen=PASS system_loader=%u\n", system_loader ? "loader" : "icd", system_loader);

    {
        VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                                 .pApplicationName = "quasar-context-matrix",
                                 .apiVersion = VK_API_VERSION_1_1};
        VkInstanceCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                                   .pApplicationInfo = &app};
        CHECK(IFN(NULL, vkCreateInstance)(&ci, NULL, &inst), "vkCreateInstance");
    }
    CHECK(IFN(inst, vkEnumeratePhysicalDevices)(inst, &physical_count, &phys),
          "vkEnumeratePhysicalDevices");
    if (!physical_count) return 1;
    {
        VkPhysicalDeviceProperties props;
        IFN(inst, vkGetPhysicalDeviceProperties)(phys, &props);
        printf("device_name=\"%s\" vendor=0x%04x device=0x%04x\n",
               props.deviceName, props.vendorID, props.deviceID);
    }
    IFN(inst, vkGetPhysicalDeviceMemoryProperties)(phys, &mp);
    IFN(inst, vkGetPhysicalDeviceQueueFamilyProperties)(phys, &family_count, NULL);
    {
        VkQueueFamilyProperties q[8];
        if (family_count > 8) family_count = 8;
        IFN(inst, vkGetPhysicalDeviceQueueFamilyProperties)(phys, &family_count, q);
        for (uint32_t i = 0; i < family_count; i++)
            if ((q[i].queueFlags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_TRANSFER_BIT)) ==
                (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_TRANSFER_BIT)) {
                graphics_family = (int)i; break;
            }
    }
    printf("graphics_queue_family=%d\n", graphics_family);
    if (graphics_family < 0) return 1;

    for (unsigned iter = 1; iter <= total; iter++) {
        bool image_ok = false;
        uint64_t fs_invocations = 0;
        if (run_iteration(inst, phys, &mp, graphics_family, vertices_tri, vs_code, vs_bytes,
                          fs_code, fs_bytes, iter, total, &image_ok, &fs_invocations))
            return 1;
        if (image_ok) pass_count++;
        if (fs_invocations == 1152) fs_hist_1152++;
    }

    printf("matrix_summary axis=D pass=%u of %u fs_invocations_eq_1152=%llu of %u\n",
           pass_count, total, (unsigned long long)fs_hist_1152, total);

    IFN(inst, vkDestroyInstance)(inst, NULL);
    free(vs_code); free(fs_code);
    return pass_count == total ? 0 : 1;
}
