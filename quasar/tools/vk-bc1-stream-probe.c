/* SPDX-License-Identifier: MIT */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop

static void texture_dependency(VkCommandBuffer cb, Img *image, bool upload, bool initialized)
{
    VkImageMemoryBarrier dependency = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask = upload ? (initialized ? VK_ACCESS_SHADER_READ_BIT : 0) : VK_ACCESS_TRANSFER_WRITE_BIT,
        .dstAccessMask = upload ? VK_ACCESS_TRANSFER_WRITE_BIT : VK_ACCESS_SHADER_READ_BIT,
        .oldLayout = upload ? (initialized ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED) : VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .newLayout = upload ? VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image->img, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    vkCmdPipelineBarrier(cb, upload ? (initialized ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT) : VK_PIPELINE_STAGE_TRANSFER_BIT,
        upload ? VK_PIPELINE_STAGE_TRANSFER_BIT : VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, NULL, 0, NULL, 1, &dependency);
}

static bool stream_case(VkFormat format, unsigned interleave)
{
    enum {updates = 8, width = 32, height = 32, pixels = width * height * 4, stride = pixels + 256};
    const uint16_t endpoints[] = {0xf800, 0x07e0, 0x001f, 0xffff};
    const uint8_t colors[][4] = {{255, 0, 0, 255}, {0, 255, 0, 255}, {0, 0, 255, 255}, {255, 255, 255, 255}};
    const VkFormat mixed_formats[] = {VK_FORMAT_BC4_UNORM_BLOCK, VK_FORMAT_BC7_UNORM_BLOCK};
    for (unsigned m = 0; m < 2; ++m)
        if ((interleave & (1u << m)) && !(fmt_features(mixed_formats[m], false) & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT)) {
            printf("bc1_stream=SKIP format=%u interleave=%u unsupported_mixed_format=%u\n", format, interleave, mixed_formats[m]);
            return true;
        }
    Img texture = img_new(format, 4, 4, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
    Img mixed[2] = {0};
    for (unsigned m = 0; m < 2; ++m)
        if (interleave & (1u << m)) mixed[m] = img_new(mixed_formats[m], 4, 4, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
    Buf input = buf_new(updates * 48, 0);
    Buf output = buf_new(256 + updates * stride, 0);
    memset(input.map, 0, input.size);
    memset(output.map, 0xa5, output.size);
    for (unsigned i = 0; i < updates; ++i) {
        memcpy(input.map + i * 48, &endpoints[i % 4], 2);
        memcpy(input.map + i * 48 + 2, &endpoints[i % 4], 2);
        input.map[i * 48 + 16] = input.map[i * 48 + 17] = (uint8_t)(i * 31);
        input.map[i * 48 + 32] = 0x40;
    }
    Target targets[updates];
    for (unsigned i = 0; i < updates; ++i) {
        targets[i].rt = img_new(VK_FORMAT_R8G8B8A8_UNORM, width, height, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
        RpDesc description = {.ncolor = 1, .color = {VK_FORMAT_R8G8B8A8_UNORM}};
        targets[i].rp = rp_new(&description);
        targets[i].fb = fb_new(targets[i].rp, 1, &targets[i].rt.view, width, height);
    }
    PipeDesc pipeline_info = pipe_defaults(targets[0].rp, "fstri.vert", "tex.frag", 1);
    VkPipeline pipeline = pipe_new(&pipeline_info);
    VkSampler sampler = smp_simple(VK_FILTER_NEAREST);
    VkCommandBuffer cb = cb_begin();
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    ds_bind(cb, ds_new(texture.view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    float constants[16] = {0, 0, 1.0f / width, 1.0f / height};
    push(cb, constants);
    rect(cb, 0, 0, width, height);
    for (unsigned i = 0; i < updates; ++i) {
        texture_dependency(cb, &texture, true, i != 0);
        VkBufferImageCopy upload = {.bufferOffset = i * 48,
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {4, 4, 1}};
        vkCmdCopyBufferToImage(cb, input.buf, texture.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &upload);
        for (unsigned m = 0; m < 2; ++m) {
            if (!(interleave & (1u << m))) continue;
            texture_dependency(cb, &mixed[m], true, i != 0);
            upload.bufferOffset = i * 48 + 16 * (m + 1);
            vkCmdCopyBufferToImage(cb, input.buf, mixed[m].img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &upload);
            texture_dependency(cb, &mixed[m], false, true);
        }
        texture_dependency(cb, &texture, false, true);
        VkClearValue clear = {.color = {{0, 0, 0, 1}}};
        rp_begin(cb, targets[i].rp, targets[i].fb, width, height, 1, &clear);
        vkCmdDraw(cb, 3, 1, 0, 0);
        vkCmdEndRenderPass(cb);
        VkMemoryBarrier rendered = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT};
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
            0, 1, &rendered, 0, NULL, 0, NULL);
        VkBufferImageCopy readback = {.bufferOffset = 256 + i * stride,
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {width, height, 1}};
        vkCmdCopyImageToBuffer(cb, targets[i].rt.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, output.buf, 1, &readback);
    }
    VkBufferMemoryBarrier host = {.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .buffer = output.buf, .size = VK_WHOLE_SIZE};
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 0, NULL, 1, &host, 0, NULL);
    finish(cb);
    unsigned wrong = 0, guards = 0;
    for (unsigned i = 0; i < 256; ++i) guards += output.map[i] != 0xa5;
    for (unsigned i = 0; i < updates; ++i) {
        for (unsigned byte = 0; byte < pixels; ++byte)
            wrong += output.map[256 + i * stride + byte] != colors[i % 4][byte % 4];
        for (unsigned byte = pixels; byte < stride; ++byte)
            guards += output.map[256 + i * stride + byte] != 0xa5;
        vkDestroyFramebuffer(dev, targets[i].fb, NULL);
        vkDestroyRenderPass(dev, targets[i].rp, NULL);
        drop_image(&targets[i].rt);
    }
    vkDestroyPipeline(dev, pipeline, NULL);
    vkDestroySampler(dev, sampler, NULL);
    drop_image(&texture);
    for (unsigned m = 0; m < 2; ++m) if (interleave & (1u << m)) drop_image(&mixed[m]);
    drop_buffer(&input); drop_buffer(&output);
    printf("bc1_stream=%s format=%u interleave=%u updates=8 same_command_buffer=1 waits_between_updates=0 wrong=%u guards=%u\n",
        wrong || guards ? "FAIL" : "PASS", format, interleave, wrong, guards);
    return !wrong && !guards;
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    init_vulkan(argv[1]);
#define LOAD_STREAM(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    EXTRA_FUNCS(LOAD_STREAM)
    const VkFormat formats[] = {VK_FORMAT_BC1_RGB_UNORM_BLOCK, VK_FORMAT_BC1_RGBA_UNORM_BLOCK,
                               VK_FORMAT_BC1_RGB_SRGB_BLOCK, VK_FORMAT_BC1_RGBA_SRGB_BLOCK};
    for (unsigned f = 0; f < ARRAY_LEN(formats); ++f)
        for (unsigned mode = 0; mode < 4; ++mode)
            if (!stream_case(formats[f], mode)) return 1;
    puts("bc1_stream_probe=PASS formats=4 modes=4 waits_between_updates=0 game_tested=0");
    return 0;
}
