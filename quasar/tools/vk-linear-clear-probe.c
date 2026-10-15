/* SPDX-License-Identifier: MIT */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop

typedef struct {
    VkFormat format;
    unsigned bytes;
    VkClearColorValue a, b;
    uint32_t expected_a[4], expected_b[4];
} Case;

static int clear_case(const Case *c)
{
    VkFormatProperties fp;
    vkGetPhysicalDeviceFormatProperties(phys, c->format, &fp);
    if (!(fp.linearTilingFeatures & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT)) {
        printf("linear_clear=SKIP format=%u reason=unsupported_linear_attachment\n", c->format);
        return 0;
    }
    unsigned w = 1024, h = 1024;
    Img im = {.fmt = c->format, .w = w, .h = h, .d = 1, .mips = 1, .layers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT, .aspect = VK_IMAGE_ASPECT_COLOR_BIT};
    VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
        .format = c->format, .extent = {w, h, 1}, .mipLevels = 1, .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_LINEAR, .usage = U_RT};
    VKC(vkCreateImage(dev, &ci, NULL, &im.img));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(dev, im.img, &req);
    VkDeviceSize guard_offset = (4096 + req.alignment - 1) / req.alignment * req.alignment;
    VkDeviceSize image_size = req.size;
    req.size += guard_offset + 4096;
    im.mem = mem_alloc(req, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    uint8_t *mapped;
    VKC(vkMapMemory(dev, im.mem, 0, VK_WHOLE_SIZE, 0, (void **)&mapped));
    memset(mapped, 0xa5, (size_t)req.size);
    VKC(vkBindImageMemory(dev, im.img, im.mem, guard_offset));
    VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = im.img,
        .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = c->format, .subresourceRange = {im.aspect, 0, 1, 0, 1}};
    VKC(vkCreateImageView(dev, &vi, NULL, &im.view)); im.sview = im.view;
    VkAttachmentDescription at = {.format = c->format, .samples = VK_SAMPLE_COUNT_1_BIT,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference ref = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass = {.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS, .colorAttachmentCount = 1, .pColorAttachments = &ref};
    VkSubpassDependency dep[2] = {
        {VK_SUBPASS_EXTERNAL, 0, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT,
         VK_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, 0},
        {0, VK_SUBPASS_EXTERNAL, VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
         VK_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, 0}};
    VkRenderPassCreateInfo rpci = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .attachmentCount = 1,
        .pAttachments = &at, .subpassCount = 1, .pSubpasses = &subpass, .dependencyCount = 2, .pDependencies = dep};
    VkRenderPass rp;
    VKC(vkCreateRenderPass(dev, &rpci, NULL, &rp));
    VkFramebuffer fb = fb_new(rp, 1, &im.view, w, h);
    Buf rb = buf_new((VkDeviceSize)w * h * c->bytes + 512, 0);
    unsigned wrong = 0, guards = 0;
    for (unsigned step = 0; step < 2; ++step) {
        VkCommandBuffer cb = cb_begin();
        if (!step) barrier(cb, &im, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        else mem_barrier(cb);
        VkClearValue clear = {.color = step ? c->b : c->a};
        VkRenderPassBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
            .renderPass = rp, .framebuffer = fb, .renderArea = step ? (VkRect2D){{17, 23}, {w - 39, h - 51}} : (VkRect2D){{0, 0}, {w, h}},
            .clearValueCount = 1, .pClearValues = &clear};
        vkCmdBeginRenderPass(cb, &bi, VK_SUBPASS_CONTENTS_INLINE);
        vkCmdEndRenderPass(cb); finish(cb);
        read_image(&im, &rb, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        for (unsigned y = 0; y < h; ++y)
            for (unsigned x = 0; x < w; ++x) {
                bool inside = step && x >= 17 && x < w - 22 && y >= 23 && y < h - 28;
                const uint8_t *expected = (const uint8_t *)(inside ? c->expected_b : c->expected_a);
                if (memcmp(rb.map + 256 + ((size_t)y * w + x) * c->bytes, expected, c->bytes)) {
                    if (!wrong) printf("linear_clear_mismatch format=%u partial=%u x=%u y=%u\n", c->format, step, x, y);
                    ++wrong;
                }
            }
        for (unsigned i = 0; i < 256; ++i) guards += rb.map[i] != 0xa5 || rb.map[256 + (size_t)w * h * c->bytes + i] != 0xa5;
        for (VkDeviceSize i = 0; i < guard_offset; ++i) guards += mapped[i] != 0xa5;
        for (VkDeviceSize i = guard_offset + image_size; i < req.size; ++i) guards += mapped[i] != 0xa5;
    }
    printf("linear_clear=%s format=%u bytes=%u full_and_partial=1 pixels_checked=%u wrong=%u image_guards=%u\n",
           wrong || guards ? "FAIL" : "PASS", c->format, c->bytes, w * h * 2, wrong, guards);
    drop_buffer(&rb); vkDestroyFramebuffer(dev, fb, NULL); vkDestroyRenderPass(dev, rp, NULL);
    vkUnmapMemory(dev, im.mem); drop_image(&im);
    return wrong || guards;
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    setvbuf(stdout, NULL, _IONBF, 0); spv_dir = argv[2]; init_vulkan(argv[1]);
#define LOAD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    EXTRA_FUNCS(LOAD)
    const Case cases[] = {
        {VK_FORMAT_R8_UNORM, 1, {.float32 = {.25f}}, {.float32 = {.75f}}, {0x40}, {0xbf}},
        {VK_FORMAT_R16_UNORM, 2, {.float32 = {.25f}}, {.float32 = {.75f}}, {0x4000}, {0xbfff}},
        {VK_FORMAT_R8G8B8A8_UNORM, 4, {.float32 = {.25f,.5f,.75f,1}}, {.float32 = {.75f,.25f,.5f,1}}, {0xffbf8040}, {0xff8040bf}},
        {VK_FORMAT_B8G8R8A8_UNORM, 4, {.float32 = {.25f,.5f,.75f,1}}, {.float32 = {.75f,.25f,.5f,1}}, {0xff4080bf}, {0xffbf4080}},
        {VK_FORMAT_R8G8B8A8_SRGB, 4, {.float32 = {.25f,.5f,.75f,1}}, {.float32 = {.75f,.25f,.5f,1}}, {0xffe1bc89}, {0xffbc89e1}},
        {VK_FORMAT_B8G8R8A8_SRGB, 4, {.float32 = {.25f,.5f,.75f,1}}, {.float32 = {.75f,.25f,.5f,1}}, {0xff89bce1}, {0xffe189bc}},
        {VK_FORMAT_R32_UINT, 4, {.uint32 = {0x13579bdf}}, {.uint32 = {0x2468ace0}}, {0x13579bdf}, {0x2468ace0}},
        {VK_FORMAT_R32G32_SFLOAT, 8, {.float32 = {.5f,.5f}}, {.float32 = {.75f,.75f}}, {0x3f000000,0x3f000000}, {0x3f400000,0x3f400000}},
        {VK_FORMAT_R16G16B16A16_SFLOAT, 8, {.float32 = {1,.5f,1,.5f}}, {.float32 = {.75f,.75f,.75f,.75f}}, {0x38003c00,0x38003c00}, {0x3a003a00,0x3a003a00}},
        {VK_FORMAT_R16G16B16A16_SFLOAT, 8, {.float32 = {.25f,.5f,.75f,1}}, {.float32 = {.75f,.75f,.75f,.75f}}, {0x38003400,0x3c003a00}, {0x3a003a00,0x3a003a00}},
        {VK_FORMAT_R32G32B32A32_SFLOAT, 16, {.float32 = {.25f,.5f,.75f,1}}, {.float32 = {.75f,.75f,.75f,.75f}}, {0x3e800000,0x3f000000,0x3f400000,0x3f800000}, {0x3f400000,0x3f400000,0x3f400000,0x3f400000}},
    };
    int failed = 0;
    for (unsigned i = 0; i < ARRAY_LEN(cases) && !failed; ++i) failed = clear_case(&cases[i]);
    vkDestroyDevice(dev, NULL);
    printf("linear_clear_probe=%s game_tested=0\n", failed ? "FAIL" : "PASS");
    return failed;
}
