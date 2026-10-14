#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main
#include <math.h>

#define EXTRA_FUNCS(X) X(vkCreateFence) X(vkWaitForFences) X(vkDestroyFence) X(vkFreeCommandBuffers) \
    X(vkDestroyImageView) X(vkDestroyImage) X(vkDestroyBuffer) X(vkUnmapMemory) X(vkFreeMemory) \
    X(vkDestroyPipeline) X(vkDestroyFramebuffer) X(vkDestroyRenderPass) X(vkDestroySampler) \
    X(vkResetDescriptorPool) X(vkCmdCopyBufferToImage2) X(vkCmdCopyImageToBuffer2) X(vkCmdCopyImage2) \
    X(vkCreateComputePipelines) X(vkCmdDispatch) X(vkDestroyPipelineLayout) \
    X(vkDestroyDescriptorPool) X(vkDestroyDescriptorSetLayout)
#define EXTRA_DECL(n) static PFN_##n n;
EXTRA_FUNCS(EXTRA_DECL)
static unsigned checked, errors;
static PFN_vkCopyMemoryToImageEXT host_upload;
static PFN_vkCopyImageToMemoryEXT host_read;
static PFN_vkTransitionImageLayoutEXT host_transition;
static PFN_vkGetDeviceImageMemoryRequirements memory_requirements;

static bool rgb8_application_format(VkFormat format)
{
    return format >= VK_FORMAT_R8G8B8_UNORM && format <= VK_FORMAT_B8G8R8_SRGB;
}

static bool rgb16_application_format(VkFormat format)
{
    return format >= VK_FORMAT_R16G16B16_UNORM && format <= VK_FORMAT_R16G16B16_SFLOAT;
}

static bool rgb32_application_format(VkFormat format)
{
    return format >= VK_FORMAT_R32G32B32_UINT && format <= VK_FORMAT_R32G32B32_SFLOAT;
}

static void finish(VkCommandBuffer cb)
{
    VkFenceCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence;
    VKC(vkCreateFence(dev, &ci, NULL, &fence));
    VKC(vkEndCommandBuffer(cb));
    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb};
    VKC(vkQueueSubmit(queue, 1, &si, fence));
    VKC(vkWaitForFences(dev, 1, &fence, VK_TRUE, 10000000000ull));
    vkDestroyFence(dev, fence, NULL);
    vkFreeCommandBuffers(dev, cpool, 1, &cb);
}

static void release_buf(Buf *b)
{
    vkUnmapMemory(dev, b->mem); vkDestroyBuffer(dev, b->buf, NULL); vkFreeMemory(dev, b->mem, NULL);
}

static void release_img(Img *im)
{
    if (im->view) vkDestroyImageView(dev, im->view, NULL);
    vkDestroyImage(dev, im->img, NULL); vkFreeMemory(dev, im->mem, NULL);
}

static uint8_t channel(uint32_t x, uint32_t y, uint32_t mip, uint32_t layer, unsigned c)
{
    if (c == 3) return 255;
    if (c > 3) return (x * 13 + y * 17 + mip * 29 + layer * 37 + c * 19) & 255;
    const unsigned values[] = {x * 13 + y * 3 + mip * 29 + layer * 37,
                              y * 17 + x * 5 + mip * 11 + layer * 23,
                              (x ^ y) * 7 + mip * 19 + layer * 41};
    return values[c] & 255;
}

static void result(const char *name, unsigned wrong)
{
    ++checked; errors += !!wrong;
    printf("RGB8 test=%s result=%s wrong=%u\n", name, wrong ? "FAIL" : "PASS", wrong);
}

static const float *srgb_reference(void)
{
    static float values[256];
    static bool ready;
    if (ready) return values;
    uint8_t bytes[256 * 4];
    for (unsigned x = 0; x < 256; ++x) {
        bytes[x * 4] = bytes[x * 4 + 1] = bytes[x * 4 + 2] = x;
        bytes[x * 4 + 3] = 255;
    }
    Img src = img_new(VK_FORMAT_R8G8B8A8_SRGB, 256, 1, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
    Buf upload = buf_data(0, bytes, sizeof(bytes));
    VkCommandBuffer cb = cb_begin();
    barrier(cb, &src, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {256, 1, 1}};
    vkCmdCopyBufferToImage(cb, upload.buf, src.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    barrier(cb, &src, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    finish(cb);
    Img dst = img_new(VK_FORMAT_R32G32B32A32_SFLOAT, 256, 1, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    VkRenderPass rp = rp_new(&(RpDesc){.ncolor = 1, .color = {dst.fmt}});
    VkFramebuffer fb = fb_new(rp, 1, &dst.view, 256, 1);
    PipeDesc pd = pipe_defaults(rp, "fstri.vert", "rgb8-family-float.frag", 1);
    VkPipeline pipeline = pipe_new(&pd);
    VkSampler sampler = smp_simple(VK_FILTER_NEAREST);
    cb = cb_begin(); rp_begin(cb, rp, fb, 256, 1, 1, &(VkClearValue){0}); rect(cb, 0, 0, 256, 1);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    ds_bind(cb, ds_new(src.view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    push_color(cb, 1, 1, 1, 1, 0.5f); vkCmdDraw(cb, 3, 1, 0, 0); vkCmdEndRenderPass(cb); finish(cb);
    Buf rb = buf_new(256 * 16, 0); cb = cb_begin();
    vkCmdCopyImageToBuffer(cb, dst.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &region);
    mem_barrier(cb); finish(cb);
    unsigned wrong = 0; float max_analytic_error = 0;
    for (unsigned x = 0; x < 256; ++x) {
        float *pixel = (float *)rb.map + 4 * x;
        values[x] = pixel[0];
        wrong += !isfinite(pixel[0]) || pixel[0] < 0 || pixel[0] > 1 || pixel[0] != pixel[1] || pixel[0] != pixel[2] || pixel[3] != 1 || (x && values[x] < values[x - 1]);
        float v = x / 255.0f, analytic = v <= 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
        max_analytic_error = fmaxf(max_analytic_error, fabsf(pixel[0] - analytic));
    }
    wrong += values[0] != 0 || values[255] != 1;
    result("rgba8-srgb-reference", wrong);
    printf("srgb_reference max_analytic_error=%.9g values=", max_analytic_error);
    for (unsigned x = 0; x < 256; ++x) printf("%s%.9g", x ? "," : "", values[x]);
    puts("");
    vkResetDescriptorPool(dev, dpool, 0); vkDestroyPipeline(dev, pipeline, NULL); vkDestroySampler(dev, sampler, NULL);
    vkDestroyFramebuffer(dev, fb, NULL); vkDestroyRenderPass(dev, rp, NULL);
    release_img(&src); release_img(&dst); release_buf(&upload); release_buf(&rb);
    ready = true; return values;
}

static void transfer_round(VkFormat format, uint32_t w, uint32_t h, uint32_t mips, uint32_t layers,
                           bool padded, bool modern)
{
    const unsigned bpp = rgb8_application_format(format) ? 3 : rgb16_application_format(format) ? 6 : rgb32_application_format(format) ? 12 :
        format == VK_FORMAT_R16G16B16A16_SFLOAT ? 8 :
        (format == VK_FORMAT_R10X6_UNORM_PACK16 || format == VK_FORMAT_R12X4_UNORM_PACK16) ? 2 : 4;
    Img image = img_new(format, w, h, mips, layers, VK_SAMPLE_COUNT_1_BIT,
        VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
    VkImageCreateInfo create = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
        .format = format, .extent = {w, h, 1}, .mipLevels = mips, .arrayLayers = layers,
        .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};
    VkDeviceImageMemoryRequirements request = {.sType = VK_STRUCTURE_TYPE_DEVICE_IMAGE_MEMORY_REQUIREMENTS,
        .pCreateInfo = &create};
    VkMemoryRequirements2 predicted = {.sType = VK_STRUCTURE_TYPE_MEMORY_REQUIREMENTS_2};
    VkMemoryRequirements actual;
    memory_requirements(dev, &request, &predicted); vkGetImageMemoryRequirements(dev, image.img, &actual);
    result("maintenance4-image-requirements", actual.size != predicted.memoryRequirements.size ||
        actual.alignment != predicted.memoryRequirements.alignment || actual.memoryTypeBits != predicted.memoryRequirements.memoryTypeBits);
    VkBufferImageCopy copies[8]; VkBufferImageCopy2 copies2[8];
    size_t total = 48;
    for (unsigned mip = 0; mip < mips; ++mip) {
        uint32_t mw = mipdim(w, mip), mh = mipdim(h, mip);
        uint32_t pitch = mw + (padded ? 5 : 0), height = mh + (padded ? 3 : 0);
        copies[mip] = (VkBufferImageCopy){.bufferOffset = total, .bufferRowLength = pitch,
            .bufferImageHeight = height, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, mip, 0, layers},
            .imageExtent = {mw, mh, 1}};
        copies2[mip] = (VkBufferImageCopy2){.sType = VK_STRUCTURE_TYPE_BUFFER_IMAGE_COPY_2,
            .bufferOffset = total, .bufferRowLength = pitch, .bufferImageHeight = height,
            .imageSubresource = copies[mip].imageSubresource, .imageExtent = copies[mip].imageExtent};
        total += (size_t)pitch * height * layers * bpp + 48;
        total = (total + 11) / 12 * 12;
    }
    Buf upload = buf_new(total, 0), readback = buf_new(total, 0);
    uint8_t *expected = malloc(total);
    memset(upload.map, 0xd3, total); memset(readback.map, 0xa5, total); memset(expected, 0xa5, total);
    for (unsigned mip = 0; mip < mips; ++mip) for (unsigned layer = 0; layer < layers; ++layer)
    for (unsigned y = 0; y < copies[mip].imageExtent.height; ++y)
    for (unsigned x = 0; x < copies[mip].imageExtent.width; ++x) for (unsigned c = 0; c < bpp; ++c) {
        size_t index = copies[mip].bufferOffset + ((size_t)layer * copies[mip].bufferImageHeight *
            copies[mip].bufferRowLength + y * copies[mip].bufferRowLength + x) * bpp + c;
        ((uint8_t *)upload.map)[index] = expected[index] = channel(x, y, mip, layer, c);
    }
    VkCommandBuffer cb = cb_begin();
    barrier(cb, &image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    if (modern) {
        VkCopyBufferToImageInfo2 info = {.sType = VK_STRUCTURE_TYPE_COPY_BUFFER_TO_IMAGE_INFO_2,
            .srcBuffer = upload.buf, .dstImage = image.img, .dstImageLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            .regionCount = mips, .pRegions = copies2};
        vkCmdCopyBufferToImage2(cb, &info);
    } else vkCmdCopyBufferToImage(cb, upload.buf, image.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, mips, copies);
    barrier(cb, &image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    if (modern) {
        VkCopyImageToBufferInfo2 info = {.sType = VK_STRUCTURE_TYPE_COPY_IMAGE_TO_BUFFER_INFO_2,
            .srcImage = image.img, .srcImageLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            .dstBuffer = readback.buf, .regionCount = mips, .pRegions = copies2};
        vkCmdCopyImageToBuffer2(cb, &info);
    } else vkCmdCopyImageToBuffer(cb, image.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buf, mips, copies);
    mem_barrier(cb); finish(cb);
    unsigned wrong = 0; for (size_t i = 0; i < total; ++i) wrong += expected[i] != ((uint8_t *)readback.map)[i];
    char name[96]; snprintf(name, sizeof(name), "roundtrip-%u-%ux%u-m%u-a%u-pad%u-api%u",
        format, w, h, mips, layers, padded, modern);
    result(name, wrong);
    if (format == VK_FORMAT_R8G8B8_UNORM) {
        Img copy = img_new(format, w, h, mips, layers, VK_SAMPLE_COUNT_1_BIT,
            VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
        VkImageCopy regions[8]; VkImageCopy2 regions2[8];
        for (unsigned mip = 0; mip < mips; ++mip) {
            regions[mip] = (VkImageCopy){.srcSubresource = copies[mip].imageSubresource,
                .dstSubresource = copies[mip].imageSubresource, .extent = copies[mip].imageExtent};
            regions2[mip] = (VkImageCopy2){.sType = VK_STRUCTURE_TYPE_IMAGE_COPY_2,
                .srcSubresource = regions[mip].srcSubresource, .dstSubresource = regions[mip].dstSubresource,
                .extent = regions[mip].extent};
        }
        memset(readback.map, 0xa5, total); cb = cb_begin();
        barrier(cb, &copy, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        if (modern) {
            VkCopyImageInfo2 info = {.sType = VK_STRUCTURE_TYPE_COPY_IMAGE_INFO_2, .srcImage = image.img,
                .srcImageLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, .dstImage = copy.img,
                .dstImageLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, .regionCount = mips, .pRegions = regions2};
            vkCmdCopyImage2(cb, &info);
        } else vkCmdCopyImage(cb, image.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, copy.img,
                             VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, mips, regions);
        barrier(cb, &copy, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        vkCmdCopyImageToBuffer(cb, copy.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buf, mips, copies);
        mem_barrier(cb); finish(cb);
        wrong = 0; for (size_t i = 0; i < total; ++i) wrong += expected[i] != ((uint8_t *)readback.map)[i];
        snprintf(name, sizeof(name), "imagecopy-%ux%u-m%u-a%u-api%u", w, h, mips, layers, modern); result(name, wrong);
        release_img(&copy);
    }
    release_img(&image); release_buf(&upload); release_buf(&readback); free(expected);
}

static unsigned mapped_channel(VkComponentSwizzle s, unsigned identity)
{
    if (s == VK_COMPONENT_SWIZZLE_IDENTITY) return identity;
    if (s == VK_COMPONENT_SWIZZLE_ZERO) return 4;
    if (s == VK_COMPONENT_SWIZZLE_ONE) return 3;
    return s - VK_COMPONENT_SWIZZLE_R;
}

static void sampling_round(VkComponentMapping mapping, VkFilter filter, bool interpolated, bool border,
                           unsigned mip, unsigned layer)
{
    const unsigned w = 7, h = 5;
    Img src = img_new(VK_FORMAT_R8G8B8_UNORM, w << mip, h << mip, mip + 1, layer + 1, VK_SAMPLE_COUNT_1_BIT,
        VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
    uint8_t bytes[w * h * 3];
    for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x)
        for (unsigned c = 0; c < 3; ++c) bytes[(y * w + x) * 3 + c] = channel(x, y, mip, layer, c);
    Buf upload = buf_data(0, bytes, sizeof(bytes));
    VkCommandBuffer cb = cb_begin();
    barrier(cb, &src, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, mip, layer, 1}, .imageExtent = {w, h, 1}};
    vkCmdCopyBufferToImage(cb, upload.buf, src.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    barrier(cb, &src, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL); finish(cb);
    vkDestroyImageView(dev, src.view, NULL);
    VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = src.img,
        .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = src.fmt, .components = mapping,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, mip, 1, layer, 1}};
    VKC(vkCreateImageView(dev, &vi, NULL, &src.view));
    Img dst = img_new(VK_FORMAT_R8G8B8A8_UNORM, w, h, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    VkSampler sampler = smp_new((SmpDesc){.filter = filter, .mip = VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addr = border ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER : VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .border = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK});
    VkRenderPass rp = rp_new(&(RpDesc){.ncolor = 1, .color = {dst.fmt}});
    VkFramebuffer fb = fb_new(rp, 1, &dst.view, w, h);
    PipeDesc pd = pipe_defaults(rp, "fstri.vert", "rgb8-sample.frag", 1);
    VkPipeline pipe = pipe_new(&pd); cb = cb_begin();
    rp_begin(cb, rp, fb, w, h, 1, &(VkClearValue){.color = {{0, 0, 0, 0}}}); rect(cb, 0, 0, w, h);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
    ds_bind(cb, ds_new(src.view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    float constants[16] = {border ? -2.0f : 0.375f, 0.375f, 0.0f, interpolated || border ? 1.0f : 0.0f};
    push(cb, constants); vkCmdDraw(cb, 3, 1, 0, 0); vkCmdEndRenderPass(cb); finish(cb);
    Buf rb = buf_new(w * h * 4, 0); cb = cb_begin();
    region.imageSubresource = (VkImageSubresourceLayers){VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    vkCmdCopyImageToBuffer(cb, dst.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &region);
    mem_barrier(cb); finish(cb);
    VkComponentSwizzle swizzles[] = {mapping.r, mapping.g, mapping.b, mapping.a}; unsigned wrong = 0;
    for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x) for (unsigned c = 0; c < 4; ++c) {
        unsigned component = mapped_channel(swizzles[c], c); float want = 0;
        if (component == 3) want = 255;
        else if (component < 3 && !border) {
            if (!interpolated) want = channel(x, y, mip, layer, component);
            else if (filter == VK_FILTER_NEAREST) want = channel(2, 1, mip, layer, component);
            else want = channel(2, 1, mip, layer, component) * 0.875f * 0.625f +
                        channel(3, 1, mip, layer, component) * 0.125f * 0.625f +
                        channel(2, 2, mip, layer, component) * 0.875f * 0.375f +
                        channel(3, 2, mip, layer, component) * 0.125f * 0.375f;
        }
        int got = ((uint8_t *)rb.map)[(y * w + x) * 4 + c];
        wrong += abs(got - (int)lrintf(want)) > (interpolated ? 1 : 0);
    }
    char name[100]; snprintf(name, sizeof(name), "sample-map%u%u%u%u-filter%u-interp%u-border%u-mip%u-layer%u",
        mapping.r, mapping.g, mapping.b, mapping.a, filter, interpolated, border, mip, layer); result(name, wrong);
    vkResetDescriptorPool(dev, dpool, 0); vkDestroyPipeline(dev, pipe, NULL);
    vkDestroyFramebuffer(dev, fb, NULL); vkDestroyRenderPass(dev, rp, NULL); vkDestroySampler(dev, sampler, NULL);
    release_img(&src); release_img(&dst); release_buf(&upload); release_buf(&rb);
}

static void clear_partial_round(void)
{
    Img image = img_new(VK_FORMAT_R8G8B8_UNORM, 7, 5, 1, 1, VK_SAMPLE_COUNT_1_BIT,
        VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
    uint8_t bytes[12]; memset(bytes, 127, sizeof(bytes)); Buf upload = buf_data(0, bytes, sizeof(bytes));
    Buf readback = buf_new(105, 0); VkCommandBuffer cb = cb_begin();
    barrier(cb, &image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkClearColorValue color = {.float32 = {1.0f, 0.0f, 1.0f, 0.0f}};
    VkImageSubresourceRange range = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdClearColorImage(cb, image.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &color, 1, &range);
    mem_barrier(cb);
    VkBufferImageCopy update = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .imageOffset = {2, 1, 0}, .imageExtent = {2, 2, 1}};
    vkCmdCopyBufferToImage(cb, upload.buf, image.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &update);
    barrier(cb, &image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    VkBufferImageCopy full = {.imageSubresource = update.imageSubresource, .imageExtent = {7, 5, 1}};
    vkCmdCopyImageToBuffer(cb, image.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buf, 1, &full);
    mem_barrier(cb); finish(cb); unsigned wrong = 0;
    for (unsigned y = 0; y < 5; ++y) for (unsigned x = 0; x < 7; ++x) for (unsigned c = 0; c < 3; ++c) {
        uint8_t want = x >= 2 && x < 4 && y >= 1 && y < 3 ? 127 : c == 1 ? 0 : 255;
        wrong += want != ((uint8_t *)readback.map)[(y * 7 + x) * 3 + c];
    }
    result("clear-and-partial-upload", wrong); release_img(&image); release_buf(&upload); release_buf(&readback);
}

static void host_round(VkFormat format)
{
    const unsigned bpp = rgb8_application_format(format) ? 3 : rgb16_application_format(format) ? 6 : rgb32_application_format(format) ? 12 :
        format == VK_FORMAT_R16G16B16A16_SFLOAT ? 8 : 4;
    Img image = img_new(format, 7, 5, 2, 3, VK_SAMPLE_COUNT_1_BIT,
        VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
        VK_IMAGE_USAGE_HOST_TRANSFER_BIT);
    VkHostImageLayoutTransitionInfoEXT transition = {.sType = VK_STRUCTURE_TYPE_HOST_IMAGE_LAYOUT_TRANSITION_INFO_EXT,
        .image = image.img, .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, .newLayout = VK_IMAGE_LAYOUT_GENERAL,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 2, 0, 3}};
    VKC(host_transition(dev, 1, &transition));
    for (unsigned mip = 0; mip < 2; ++mip) {
        unsigned w = mipdim(7, mip), h = mipdim(5, mip), pitch = w + 5, height = h + 3;
        size_t size = (size_t)pitch * height * 3 * bpp + 48;
        uint8_t *input = malloc(size), *output = malloc(size), *expected = malloc(size);
        memset(input, 0xd3, size); memset(output, 0xa5, size); memset(expected, 0xa5, size);
        for (unsigned layer = 0; layer < 3; ++layer) for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x) for (unsigned c = 0; c < bpp; ++c) {
            size_t i = 24 + ((size_t)layer * height * pitch + y * pitch + x) * bpp + c;
            input[i] = expected[i] = channel(x, y, mip, layer, c);
        }
        VkMemoryToImageCopyEXT to = {.sType = VK_STRUCTURE_TYPE_MEMORY_TO_IMAGE_COPY_EXT, .pHostPointer = input + 24,
            .memoryRowLength = pitch, .memoryImageHeight = height,
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, mip, 0, 3}, .imageExtent = {w, h, 1}};
        VkCopyMemoryToImageInfoEXT upload = {.sType = VK_STRUCTURE_TYPE_COPY_MEMORY_TO_IMAGE_INFO_EXT,
            .dstImage = image.img, .dstImageLayout = VK_IMAGE_LAYOUT_GENERAL, .regionCount = 1, .pRegions = &to};
        VKC(host_upload(dev, &upload));
        VkImageToMemoryCopyEXT from = {.sType = VK_STRUCTURE_TYPE_IMAGE_TO_MEMORY_COPY_EXT, .pHostPointer = output + 24,
            .memoryRowLength = pitch, .memoryImageHeight = height, .imageSubresource = to.imageSubresource,
            .imageExtent = to.imageExtent};
        VkCopyImageToMemoryInfoEXT read = {.sType = VK_STRUCTURE_TYPE_COPY_IMAGE_TO_MEMORY_INFO_EXT,
            .srcImage = image.img, .srcImageLayout = VK_IMAGE_LAYOUT_GENERAL, .regionCount = 1, .pRegions = &from};
        VKC(host_read(dev, &read)); unsigned wrong = 0;
        for (size_t i = 0; i < size; ++i) wrong += output[i] != expected[i];
        char name[64]; snprintf(name, sizeof(name), "host-format%u-mip%u-array-padding", format, mip); result(name, wrong);
        Buf rb = buf_new(w * h * 3 * bpp, 0); VkCommandBuffer cb = cb_begin();
        VkBufferImageCopy region = {.imageSubresource = to.imageSubresource, .imageExtent = to.imageExtent};
        vkCmdCopyImageToBuffer(cb, image.img, VK_IMAGE_LAYOUT_GENERAL, rb.buf, 1, &region); mem_barrier(cb); finish(cb);
        wrong = 0;
        for (unsigned layer = 0; layer < 3; ++layer) for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x) for (unsigned c = 0; c < bpp; ++c)
            wrong += ((uint8_t *)rb.map)[((layer * h + y) * w + x) * bpp + c] != channel(x, y, mip, layer, c);
        snprintf(name, sizeof(name), "host-to-gpu-format%u-mip%u", format, mip); result(name, wrong);
        free(input); free(output); free(expected); release_buf(&rb);
    }
    release_img(&image);
}

static void sampled_values(Img *source, VkImageView view, VkFormat target_format, const char *fragment,
                           const void *expected, unsigned bpp, bool compare, const char *name)
{
    Img dst = img_new(target_format, 7, 5, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    VkRenderPass rp = rp_new(&(RpDesc){.ncolor = 1, .color = {target_format}});
    VkFramebuffer fb = fb_new(rp, 1, &dst.view, 7, 5);
    PipeDesc pd = pipe_defaults(rp, "fstri.vert", fragment, 1); VkPipeline pipeline = pipe_new(&pd);
    VkSampler sampler = smp_new((SmpDesc){.filter = VK_FILTER_NEAREST, .mip = VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addr = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, .compare = compare, .cop = VK_COMPARE_OP_LESS_OR_EQUAL});
    VkCommandBuffer cb = cb_begin();
    barrier(cb, source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    rp_begin(cb, rp, fb, 7, 5, 1, &(VkClearValue){0}); rect(cb, 0, 0, 7, 5);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    ds_bind(cb, ds_new(view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    float constants[16] = {0.125f}; push(cb, constants); vkCmdDraw(cb, 3, 1, 0, 0); vkCmdEndRenderPass(cb);
    barrier(cb, source, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    Buf rb = buf_new(35 * bpp, 0);
    VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {7, 5, 1}};
    vkCmdCopyImageToBuffer(cb, dst.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &copy);
    mem_barrier(cb); finish(cb); unsigned wrong = 0;
    for (unsigned i = 0; i < 35; ++i) wrong += memcmp((uint8_t *)rb.map + i * bpp, expected, bpp) != 0;
    result(name, wrong); vkResetDescriptorPool(dev, dpool, 0); vkDestroyPipeline(dev, pipeline, NULL);
    vkDestroySampler(dev, sampler, NULL); vkDestroyFramebuffer(dev, fb, NULL); vkDestroyRenderPass(dev, rp, NULL);
    release_img(&dst); release_buf(&rb);
}

static void color_round(VkFormat format, bool blend)
{
    Img image = img_new(format, 7, 5, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    VkRenderPass rp = rp_new(&(RpDesc){.ncolor = 1, .color = {format}});
    VkFramebuffer fb = fb_new(rp, 1, &image.view, 7, 5);
    PipeDesc pd = pipe_defaults(rp, "fstri.vert", "format-flat.frag", 1);
    if (blend) blend_set(&pd.blend[0], VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                        VK_BLEND_OP_ADD, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ZERO, VK_BLEND_OP_ADD);
    VkPipeline pipe = pipe_new(&pd);
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp, fb, 7, 5, 1, &(VkClearValue){.color = {{0, 0, 0, 1}}}); rect(cb, 0, 0, 7, 5);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
    float constants[16] = {blend ? 1.0f : 0.5f, 0, blend ? 1.0f : 0.5f, blend ? 0.5f : 1.0f};
    push(cb, constants); vkCmdDraw(cb, 3, 1, 0, 0); vkCmdEndRenderPass(cb); finish(cb);
    unsigned bpp = format == VK_FORMAT_R16G16B16A16_SFLOAT ? 8 : 4;
    Buf rb = buf_new(7 * 5 * bpp, 0); cb = cb_begin();
    VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {7, 5, 1}};
    vkCmdCopyImageToBuffer(cb, image.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &region);
    mem_barrier(cb); finish(cb); unsigned wrong = 0;
    for (unsigned i = 0; i < 35; ++i) {
        if (format == VK_FORMAT_R16G16B16A16_SFLOAT) {
            uint16_t expected[] = {0x3800, 0, 0x3800, blend ? 0x3800 : 0x3c00};
            wrong += memcmp((uint8_t *)rb.map + i * 8, expected, 8) != 0;
        } else if (format == VK_FORMAT_A2B10G10R10_UNORM_PACK32) {
            uint32_t value; memcpy(&value, (uint8_t *)rb.map + i * 4, 4);
            wrong += abs((int)(value & 1023) - 512) > 1 || ((value >> 10) & 1023) != 0 ||
                abs((int)((value >> 20) & 1023) - 512) > 1 || (value >> 30) != (blend ? 2u : 3u);
        } else {
            uint8_t *value = (uint8_t *)rb.map + i * 4;
            wrong += abs((int)value[0] - 128) > 1 || value[1] || abs((int)value[2] - 128) > 1 ||
                abs((int)value[3] - (blend ? 128 : 255)) > 1;
        }
    }
    char name[64]; snprintf(name, sizeof(name), "color-attachment-format%u-blend%u", format, blend); result(name, wrong);
    vkDestroyPipeline(dev, pipe, NULL); vkDestroyFramebuffer(dev, fb, NULL); vkDestroyRenderPass(dev, rp, NULL);
    release_img(&image); release_buf(&rb);
}

static void storage_round(void)
{
    Img image = img_new(VK_FORMAT_R16G16B16A16_SFLOAT, 7, 5, 1, 1, VK_SAMPLE_COUNT_1_BIT,
        VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    VkDescriptorSetLayoutBinding binding = {0, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo dci = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 1, .pBindings = &binding};
    VkDescriptorSetLayout layout; VKC(vkCreateDescriptorSetLayout(dev, &dci, NULL, &layout));
    VkPipelineLayoutCreateInfo pci = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &layout};
    VkPipelineLayout pipeline_layout; VKC(vkCreatePipelineLayout(dev, &pci, NULL, &pipeline_layout));
    VkComputePipelineCreateInfo cp = {.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .layout = pipeline_layout, .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = shader("format-storage.comp"), .pName = "main"}};
    VkPipeline pipeline; VKC(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cp, NULL, &pipeline));
    VkDescriptorPoolSize pool_size = {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1};
    VkDescriptorPoolCreateInfo pool_ci = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &pool_size};
    VkDescriptorPool pool; VKC(vkCreateDescriptorPool(dev, &pool_ci, NULL, &pool));
    VkDescriptorSetAllocateInfo allocate = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = pool, .descriptorSetCount = 1, .pSetLayouts = &layout};
    VkDescriptorSet set; VKC(vkAllocateDescriptorSets(dev, &allocate, &set));
    VkDescriptorImageInfo ii = {.imageView = image.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
    VkWriteDescriptorSet write = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set,
        .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .pImageInfo = &ii};
    vkUpdateDescriptorSets(dev, 1, &write, 0, NULL);
    VkCommandBuffer cb = cb_begin(); barrier(cb, &image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline_layout, 0, 1, &set, 0, NULL);
    vkCmdDispatch(cb, 1, 1, 1);
    barrier(cb, &image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    Buf rb = buf_new(35 * 8, 0);
    VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {7, 5, 1}};
    vkCmdCopyImageToBuffer(cb, image.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &region);
    mem_barrier(cb); finish(cb); unsigned wrong = 0;
    const uint16_t expected[] = {0xbc00, 0x3c00, 0x4400, 0x3c00};
    for (unsigned i = 0; i < 35; ++i) wrong += memcmp((uint8_t *)rb.map + i * 8, expected, 8) != 0;
    result("rgba16f-storage-load-store-barrier", wrong);
    sampled_values(&image, image.view, image.fmt, "rgb8-sample.frag", expected, 8, false,
                   "rgba16f-sampling-preserves-negative-and-hdr");
    vkDestroyPipeline(dev, pipeline, NULL); vkDestroyPipelineLayout(dev, pipeline_layout, NULL);
    vkDestroyDescriptorPool(dev, pool, NULL); vkDestroyDescriptorSetLayout(dev, layout, NULL);
    release_img(&image); release_buf(&rb);
}

static void depth_round(void)
{
    Img image = img_new(VK_FORMAT_D32_SFLOAT_S8_UINT, 7, 5, 1, 1, VK_SAMPLE_COUNT_1_BIT,
        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
    VkCommandBuffer cb = cb_begin(); barrier(cb, &image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkClearDepthStencilValue clear = {0.5f, 0x5a};
    VkImageSubresourceRange range = {image.aspect, 0, 1, 0, 1};
    vkCmdClearDepthStencilImage(cb, image.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &clear, 1, &range);
    barrier(cb, &image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    Buf rb = buf_new(35 * 4 + 40, 0);
    VkBufferImageCopy regions[] = {{.imageSubresource = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 0, 1}, .imageExtent = {7, 5, 1}},
        {.bufferOffset = 144, .imageSubresource = {VK_IMAGE_ASPECT_STENCIL_BIT, 0, 0, 1}, .imageExtent = {7, 5, 1}}};
    vkCmdCopyImageToBuffer(cb, image.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 2, regions);
    mem_barrier(cb); finish(cb); unsigned wrong = 0;
    for (unsigned i = 0; i < 35; ++i) {
        float depth; memcpy(&depth, (uint8_t *)rb.map + i * 4, 4);
        wrong += depth != 0.5f || ((uint8_t *)rb.map)[144 + i] != 0x5a;
    }
    result("d32s8-clear-transfer-separate-aspects", wrong);
    VkRenderPass rp = rp_new(&(RpDesc){.depth = image.fmt});
    VkFramebuffer fb = fb_new(rp, 1, &image.view, 7, 5);
    PipeDesc pd = pipe_defaults(rp, "fstri.vert", "format-flat.frag", 0);
    pd.depth_test = true; pd.depth_write = true; pd.depth_op = VK_COMPARE_OP_ALWAYS; pd.stencil = true;
    pd.st = (VkStencilOpState){.failOp = VK_STENCIL_OP_KEEP, .passOp = VK_STENCIL_OP_REPLACE,
        .depthFailOp = VK_STENCIL_OP_KEEP, .compareOp = VK_COMPARE_OP_ALWAYS, .compareMask = 255, .writeMask = 255};
    VkPipeline pipe = pipe_new(&pd); cb = cb_begin();
    rp_begin(cb, rp, fb, 7, 5, 1, &(VkClearValue){.depthStencil = {0.5f, 0x5a}}); rect(cb, 0, 0, 7, 5);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
    vkCmdSetStencilReference(cb, VK_STENCIL_FACE_FRONT_AND_BACK, 0x33);
    float constants[16] = {0}; constants[12] = 0.25f; push(cb, constants); vkCmdDraw(cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(cb);
    vkCmdCopyImageToBuffer(cb, image.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 2, regions);
    mem_barrier(cb); finish(cb); wrong = 0;
    for (unsigned i = 0; i < 35; ++i) {
        float depth; memcpy(&depth, (uint8_t *)rb.map + i * 4, 4);
        wrong += depth != 0.25f || ((uint8_t *)rb.map)[144 + i] != 0x33;
    }
    result("d32s8-render-attachment", wrong);
    uint8_t sampled[] = {64, 0, 0, 255};
    sampled_values(&image, image.sview, VK_FORMAT_R8G8B8A8_UNORM, "rgb8-sample.frag", sampled, 4, false,
                   "d32s8-depth-sampling");
    uint8_t shadow[] = {255, 255, 255, 255};
    sampled_values(&image, image.sview, VK_FORMAT_R8G8B8A8_UNORM, "format-shadow.frag", shadow, 4, true,
                   "d32s8-depth-comparison");
    VkImageViewCreateInfo view_info = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = image.img, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = image.fmt,
        .subresourceRange = {VK_IMAGE_ASPECT_STENCIL_BIT, 0, 1, 0, 1}};
    VkImageView stencil_view; VKC(vkCreateImageView(dev, &view_info, NULL, &stencil_view));
    uint8_t stencil[] = {0x33, 0, 0, 255};
    sampled_values(&image, stencil_view, VK_FORMAT_R8G8B8A8_UNORM, "format-stencil.frag", stencil, 4, false,
                   "d32s8-stencil-sampling");
    vkDestroyImageView(dev, stencil_view, NULL); vkDestroyPipeline(dev, pipe, NULL);
    vkDestroyFramebuffer(dev, fb, NULL); vkDestroyRenderPass(dev, rp, NULL);
    vkDestroyImageView(dev, image.sview, NULL); release_img(&image); release_buf(&rb);
}

static void rgb8_queries(void)
{
    PFN_vkGetPhysicalDeviceImageFormatProperties2 query = (PFN_vkGetPhysicalDeviceImageFormatProperties2)
        gipa(inst, "vkGetPhysicalDeviceImageFormatProperties2");
    for (unsigned variant = 0; variant < 13; ++variant) {
        VkPhysicalDeviceImageFormatInfo2 info = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2,
            .format = VK_FORMAT_R8G8B8_UNORM, .type = VK_IMAGE_TYPE_2D, .tiling = VK_IMAGE_TILING_OPTIMAL,
            .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};
        VkPhysicalDeviceExternalImageFormatInfo external = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_IMAGE_FORMAT_INFO,
            .handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT};
        bool expected = variant == 0 || variant == 6 || variant == 11;
        switch (variant) {
        case 1: info.tiling = VK_IMAGE_TILING_LINEAR; break;
        case 2: info.type = VK_IMAGE_TYPE_1D; break;
        case 3: info.type = VK_IMAGE_TYPE_3D; break;
        case 4: info.usage = VK_IMAGE_USAGE_STORAGE_BIT; break;
        case 5: info.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT; break;
        case 6: info.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT; break;
        case 7: info.flags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT; break;
        case 8: info.flags = VK_IMAGE_CREATE_EXTENDED_USAGE_BIT; break;
        case 9: info.flags = VK_IMAGE_CREATE_SPARSE_BINDING_BIT; break;
        case 10: info.pNext = &external; break;
        case 11: info.usage |= VK_IMAGE_USAGE_HOST_TRANSFER_BIT; break;
        case 12: info.usage |= VK_IMAGE_USAGE_STORAGE_BIT; break;
        }
        VkImageFormatProperties2 out = {.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2};
        VkResult value = query(phys, &info, &out);
        unsigned wrong = (value == VK_SUCCESS) != expected;
        if (value == VK_SUCCESS) wrong += out.imageFormatProperties.sampleCounts != VK_SAMPLE_COUNT_1_BIT;
        char name[64]; snprintf(name, sizeof(name), "query-scope-%u", variant); result(name, wrong);
    }
}

#ifndef QUASAR_RGB8_NO_MAIN
int main(int argc, char **argv)
{
    if (argc != 4) return 2;
    setvbuf(stdout, NULL, _IONBF, 0); spv_dir = argv[2]; probe_api_version = VK_API_VERSION_1_3;
    bool rgb8 = !strcmp(argv[3], "rgb8");
    bool host_rgba = !strcmp(argv[3], "host-rgba") || !strcmp(argv[3], "ops");
    bool ops = !strcmp(argv[3], "ops") || !strcmp(argv[3], "ops-stock");
    VkPhysicalDeviceMaintenance4Features maintenance4 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_4_FEATURES,
        .maintenance4 = VK_TRUE};
    VkPhysicalDeviceHostImageCopyFeaturesEXT host = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_HOST_IMAGE_COPY_FEATURES_EXT,
        .pNext = &maintenance4, .hostImageCopy = VK_TRUE};
    const char *extensions[] = {VK_EXT_HOST_IMAGE_COPY_EXTENSION_NAME};
    if (rgb8 || host_rgba) { probe_device_features = &host; probe_device_extensions = extensions; probe_device_extension_count = 1; }
    else probe_device_features = &maintenance4;
    init_vulkan(argv[1]);
#define EXTRA_LOAD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 2;
    EXTRA_FUNCS(EXTRA_LOAD)
    host_upload = (PFN_vkCopyMemoryToImageEXT)vkGetDeviceProcAddr(dev, "vkCopyMemoryToImageEXT");
    host_read = (PFN_vkCopyImageToMemoryEXT)vkGetDeviceProcAddr(dev, "vkCopyImageToMemoryEXT");
    host_transition = (PFN_vkTransitionImageLayoutEXT)vkGetDeviceProcAddr(dev, "vkTransitionImageLayoutEXT");
    memory_requirements = (PFN_vkGetDeviceImageMemoryRequirements)vkGetDeviceProcAddr(dev, "vkGetDeviceImageMemoryRequirements");
    if (!memory_requirements) return 2;
    VkFormat f = rgb8 ? VK_FORMAT_R8G8B8_UNORM : VK_FORMAT_R8G8B8A8_UNORM;
    const unsigned sizes[][2] = {{1, 1}, {7, 5}, {257, 129}};
    for (unsigned s = 0; s < ARRAY_LEN(sizes); ++s) for (unsigned api = 0; api < 2; ++api)
        transfer_round(f, sizes[s][0], sizes[s][1], s == 2 ? 3 : 1, s ? 3 : 1, s != 0, api);
    if (rgb8) {
        rgb8_queries();
        sampling_round((VkComponentMapping){0}, VK_FILTER_NEAREST, false, false, 0, 0);
        sampling_round((VkComponentMapping){VK_COMPONENT_SWIZZLE_B, VK_COMPONENT_SWIZZLE_G,
            VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_A}, VK_FILTER_NEAREST, false, false, 0, 0);
        sampling_round((VkComponentMapping){VK_COMPONENT_SWIZZLE_A, VK_COMPONENT_SWIZZLE_ZERO,
            VK_COMPONENT_SWIZZLE_ONE, VK_COMPONENT_SWIZZLE_R}, VK_FILTER_NEAREST, false, false, 0, 0);
        sampling_round((VkComponentMapping){0}, VK_FILTER_NEAREST, true, false, 0, 0);
        sampling_round((VkComponentMapping){0}, VK_FILTER_LINEAR, true, false, 0, 0);
        sampling_round((VkComponentMapping){0}, VK_FILTER_NEAREST, false, true, 0, 0);
        sampling_round((VkComponentMapping){0}, VK_FILTER_NEAREST, false, false, 1, 2);
        sampling_round((VkComponentMapping){0}, VK_FILTER_LINEAR, true, false, 2, 2);
        clear_partial_round(); host_round(VK_FORMAT_R8G8B8_UNORM);
        transfer_round(VK_FORMAT_R8G8B8A8_UNORM, 7, 5, 1, 1, true, true);
    }
    if (host_rgba) host_round(VK_FORMAT_R8G8B8A8_UNORM);
    if (ops) {
        const VkFormat colors[] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_A2B10G10R10_UNORM_PACK32,
            VK_FORMAT_R16G16B16A16_SFLOAT};
        for (unsigned i = 0; i < ARRAY_LEN(colors); ++i) for (unsigned blend = 0; blend < 2; ++blend)
            color_round(colors[i], blend);
        storage_round(); depth_round();
        if (host_rgba) {
            host_round(VK_FORMAT_R16G16B16A16_SFLOAT);
            host_round(VK_FORMAT_A2B10G10R10_UNORM_PACK32);
        }
    }
    printf("rgb8_probe=%s checked=%u errors=%u\n", errors ? "FAIL" : "PASS", checked, errors);
    return errors ? 1 : 0;
}
#endif /* QUASAR_RGB8_NO_MAIN */
