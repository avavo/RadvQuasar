#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main
#include <errno.h>

#define EXTRA_FUNCS(X) \
    X(vkCreateFence) X(vkWaitForFences) X(vkDestroyFence) \
    X(vkFreeCommandBuffers) X(vkDestroyImageView) X(vkDestroyImage) \
    X(vkDestroyBuffer) X(vkUnmapMemory) X(vkFreeMemory) \
    X(vkDestroyPipeline) X(vkDestroyFramebuffer) X(vkDestroyRenderPass) \
    X(vkDestroySampler) X(vkResetDescriptorPool) X(vkDestroyDevice)
#define EXTRA_DECL(n) static PFN_##n n;
EXTRA_FUNCS(EXTRA_DECL)

static uint64_t total_wrong, total_guards;
static const char *sample_shader = "tex.frag";

static void snapshot(const char *phase)
{
    uint64_t gpu_bytes = 0;
    bool found = false;
    FILE *file = fopen("/sys/kernel/gpu/mem_info", "r");
    if (file) {
        char line[256];
        int pid;
        unsigned long long bytes;
        while (fgets(line, sizeof(line), file)) {
            if (sscanf(line, "pid: %d %llu", &pid, &bytes) == 2 && pid == getpid()) {
                gpu_bytes += bytes;
                found = true;
            }
        }
        fclose(file);
    }
    printf("MEM phase=%s pid=%d gpu_bytes=%llu gpu_counter_available=%d\n",
           phase, getpid(), (unsigned long long)gpu_bytes, found);
}

static void finish(VkCommandBuffer cb)
{
    VkFenceCreateInfo info = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence;
    VKC(vkCreateFence(dev, &info, NULL, &fence));
    VKC(vkEndCommandBuffer(cb));
    VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                          .commandBufferCount = 1, .pCommandBuffers = &cb};
    VKC(vkQueueSubmit(queue, 1, &submit, fence));
    VkResult result = vkWaitForFences(dev, 1, &fence, VK_TRUE, 15000000000ull);
    if (result != VK_SUCCESS) {
        printf("FAIL finite_fence_wait=%d no_further_submit=1\n", result);
        exit(1);
    }
    vkDestroyFence(dev, fence, NULL);
    vkFreeCommandBuffers(dev, cpool, 1, &cb);
}

static void drop_buffer(Buf *buffer)
{
    if (buffer->map) vkUnmapMemory(dev, buffer->mem);
    vkDestroyBuffer(dev, buffer->buf, NULL);
    vkFreeMemory(dev, buffer->mem, NULL);
}

static void drop_image(Img *image)
{
    if (image->sview && image->sview != image->view)
        vkDestroyImageView(dev, image->sview, NULL);
    if (image->view) vkDestroyImageView(dev, image->view, NULL);
    vkDestroyImage(dev, image->img, NULL);
    vkFreeMemory(dev, image->mem, NULL);
}

static uint32_t pixel(uint32_t x, uint32_t y, uint32_t round)
{
    return 0xff000000u | ((x * 13u + round * 7u) & 255u) |
           (((y * 17u + round * 11u) & 255u) << 8) |
           (((x ^ y ^ (round * 19u)) & 255u) << 16);
}

static uint32_t bcn_pixel(uint32_t x, uint32_t y, uint32_t round)
{
    const uint32_t colors[] = {0xff0000ffu, 0xff00ff00u, 0xffff0000u, 0xffffffffu};
    return colors[(x / 4 + y / 4 + round) & 3];
}

static void check(const char *path, const Buf *readback, uint32_t w, uint32_t h, uint32_t round, bool bcn)
{
    uint64_t wrong = 0, guards = 0;
    size_t bytes = (size_t)w * h * 4;
    uint32_t first = 0, expected_first = 0, actual_first = 0;
    for (uint32_t y = 0; y < h; y++) {
        for (uint32_t x = 0; x < w; x++) {
            uint32_t actual;
            memcpy(&actual, readback->map + 256 + ((size_t)y * w + x) * 4, 4);
            uint32_t expected = bcn ? bcn_pixel(x, y, round) : pixel(x, y, round);
            if (actual != expected) {
                if (!wrong) { first = y * w + x; expected_first = expected; actual_first = actual; }
                wrong++;
            }
        }
    }
    for (size_t i = 0; i < 256; i++) {
        guards += readback->map[i] != 0xa5;
        guards += readback->map[256 + bytes + i] != 0xa5;
    }
    printf("IMAGE path=%s round=%u size=%ux%u wrong=%llu guard_violations=%llu first=%u expected=0x%08x actual=0x%08x\n",
           path, round, w, h, (unsigned long long)wrong, (unsigned long long)guards,
           first, expected_first, actual_first);
    total_wrong += wrong;
    total_guards += guards;
}

static void read_image(Img *image, Buf *readback, VkImageLayout from)
{
    memset(readback->map, 0xa5, (size_t)readback->size);
    VkCommandBuffer cb = cb_begin();
    if (from != VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL)
        barrier(cb, image, from, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    VkBufferImageCopy copy = {.bufferOffset = 256,
                             .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                             .imageExtent = {image->w, image->h, 1}};
    vkCmdCopyImageToBuffer(cb, image->img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                          readback->buf, 1, &copy);
    if (from != VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL)
        barrier(cb, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, from);
    mem_barrier(cb);
    finish(cb);
}

static void image_round(uint32_t w, uint32_t h, uint32_t round, VkSampler sampler)
{
    size_t bytes = (size_t)w * h * 4;
    uint32_t stride = w + 8;
    Buf upload = buf_new(256 + (VkDeviceSize)stride * (h + 2) * 4 + 256, 0);
    Buf readback = buf_new(bytes + 512, 0);
    memset(upload.map, 0x6c, (size_t)upload.size);
    for (uint32_t y = 0; y < h; y++) {
        for (uint32_t x = 0; x < w; x++) {
            uint32_t value = pixel(x, y, round);
            memcpy(upload.map + 256 + ((size_t)y * stride + x) * 4, &value, 4);
        }
    }
    Img texture = img_new(VK_FORMAT_R8G8B8A8_UNORM, w, h, 1, 1,
                          VK_SAMPLE_COUNT_1_BIT, U_TEX | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    VkCommandBuffer cb = cb_begin();
    barrier(cb, &texture, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy copy = {.bufferOffset = 256, .bufferRowLength = stride,
                             .bufferImageHeight = h + 2,
                             .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                             .imageExtent = {w, h, 1}};
    vkCmdCopyBufferToImage(cb, upload.buf, texture.img,
                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
    barrier(cb, &texture, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
             VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    finish(cb);
    read_image(&texture, &readback, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    check("padded_transfer", &readback, w, h, round, false);

    Target target = target_begin(VK_FORMAT_R8G8B8A8_UNORM, w, h);
    PipeDesc pd = pipe_defaults(target.rp, "fstri.vert", sample_shader, 1);
    VkPipeline pipeline = pipe_new(&pd);
    vkCmdBindPipeline(target.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    ds_bind(target.cb, ds_new(texture.view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    float pc[16] = {0, 0, 1.0f / w, 1.0f / h};
    push(target.cb, pc);
    vkCmdDraw(target.cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(target.cb);
    finish(target.cb);
    read_image(&target.rt, &readback, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    check("sampled_fragment", &readback, w, h, round, false);
    VKC(vkResetDescriptorPool(dev, dpool, 0));
    vkDestroyPipeline(dev, pipeline, NULL);
    vkDestroyFramebuffer(dev, target.fb, NULL);
    vkDestroyRenderPass(dev, target.rp, NULL);
    drop_image(&target.rt);
    drop_image(&texture);
    drop_buffer(&upload);
    drop_buffer(&readback);
}

static unsigned bcn_cases;

static void bcn_round(VkFormat format, uint32_t round, VkSampler sampler)
{
    const uint32_t w = 256, h = 128;
    const char *name = format == VK_FORMAT_BC1_RGBA_UNORM_BLOCK ? "bc1_fragment" : "bc3_fragment";
    if (!feats.textureCompressionBC || !(fmt_features(format, false) & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT)) {
        printf("SKIP path=%s missing_bc_support=1\n", name);
        return;
    }
    const unsigned block_bytes = format == VK_FORMAT_BC1_RGBA_UNORM_BLOCK ? 8 : 16;
    const uint16_t colors[] = {0xf800, 0x07e0, 0x001f, 0xffff};
    Buf upload = buf_new((VkDeviceSize)(w / 4) * (h / 4) * block_bytes, 0);
    for (uint32_t y = 0; y < h / 4; y++) {
        for (uint32_t x = 0; x < w / 4; x++) {
            uint8_t *block = upload.map + ((size_t)y * (w / 4) + x) * block_bytes;
            memset(block, 0, block_bytes);
            if (block_bytes == 16) { block[0] = 255; block += 8; }
            uint16_t color = colors[(x + y + round) & 3];
            memcpy(block, &color, 2);
        }
    }
    Img texture = img_new(format, w, h, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
    VkCommandBuffer cb = cb_begin();
    barrier(cb, &texture, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                             .imageExtent = {w, h, 1}};
    vkCmdCopyBufferToImage(cb, upload.buf, texture.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
    barrier(cb, &texture, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    finish(cb);
    Target target = target_begin(VK_FORMAT_R8G8B8A8_UNORM, w, h);
    PipeDesc pd = pipe_defaults(target.rp, "fstri.vert", sample_shader, 1);
    VkPipeline pipeline = pipe_new(&pd);
    vkCmdBindPipeline(target.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    ds_bind(target.cb, ds_new(texture.view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    float pc[16] = {0, 0, 1.0f / w, 1.0f / h};
    push(target.cb, pc);
    vkCmdDraw(target.cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(target.cb);
    finish(target.cb);
    Buf readback = buf_new((VkDeviceSize)w * h * 4 + 512, 0);
    read_image(&target.rt, &readback, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    check(name, &readback, w, h, round, true);
    bcn_cases++;
    VKC(vkResetDescriptorPool(dev, dpool, 0));
    vkDestroyPipeline(dev, pipeline, NULL);
    vkDestroyFramebuffer(dev, target.fb, NULL);
    vkDestroyRenderPass(dev, target.rp, NULL);
    drop_image(&target.rt);
    drop_image(&texture);
    drop_buffer(&upload);
    drop_buffer(&readback);
}

#ifndef QUASAR_IMAGE_MEMORY_NO_MAIN
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 5 && argc != 6) {
        printf("usage: vk-image-memory-probe <icd.so|system> <spv_dir> <rounds:1..32> <resident_mib:0..256> [tex.frag|tex-grad.frag|tex-grad-offset.frag]\n");
        return 2;
    }
    if (argc == 6) {
        if (strcmp(argv[5], "tex.frag") && strcmp(argv[5], "tex-grad.frag") &&
            strcmp(argv[5], "tex-grad-offset.frag")) return 2;
        sample_shader = argv[5];
    }
    char *end;
    unsigned long rounds = strtoul(argv[3], &end, 10);
    if (!*argv[3] || *end || rounds < 1 || rounds > 32) return 2;
    unsigned long resident = strtoul(argv[4], &end, 10);
    if (!*argv[4] || *end || resident > 256) return 2;
    spv_dir = argv[2];
    init_vulkan(argv[1]);
#define EXTRA_LOAD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    EXTRA_FUNCS(EXTRA_LOAD)
    snapshot("initial");
    Buf pressure[64] = {0};
    unsigned count = (unsigned)((resident + 3) / 4);
    if (count) {
        VkCommandBuffer cb = cb_begin();
        for (unsigned i = 0; i < count; i++) {
            pressure[i].size = (VkDeviceSize)(resident - i * 4 < 4 ? resident - i * 4 : 4) << 20;
            VkBufferCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                                    .size = pressure[i].size, .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT};
            VKC(vkCreateBuffer(dev, &ci, NULL, &pressure[i].buf));
            VkMemoryRequirements req;
            vkGetBufferMemoryRequirements(dev, pressure[i].buf, &req);
            pressure[i].mem = mem_alloc(req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0);
            VKC(vkBindBufferMemory(dev, pressure[i].buf, pressure[i].mem, 0));
            vkCmdFillBuffer(cb, pressure[i].buf, 0, VK_WHOLE_SIZE, 0x12345678);
        }
        mem_barrier(cb);
        finish(cb);
    }
    snapshot("resident");
    VkSampler sampler = smp_simple(VK_FILTER_NEAREST);
    const uint32_t sizes[][2] = {{64, 64}, {257, 129}, {1280, 720}, {1920, 1080}};
    bool bcn = getenv("QUASAR_PROBE_BCN") && !strcmp(getenv("QUASAR_PROBE_BCN"), "1");
    for (uint32_t round = 0; round < rounds; round++) {
        for (unsigned size = 0; size < ARRAY_LEN(sizes); size++)
            image_round(sizes[size][0], sizes[size][1], round, sampler);
        if (bcn) {
            bcn_round(VK_FORMAT_BC1_RGBA_UNORM_BLOCK, round, sampler);
            bcn_round(VK_FORMAT_BC3_UNORM_BLOCK, round, sampler);
        }
        snapshot("round_released");
    }
    vkDestroySampler(dev, sampler, NULL);
    for (unsigned i = 0; i < count; i++) drop_buffer(&pressure[i]);
    snapshot("resident_released");
    vkDestroyDevice(dev, NULL);
    snapshot("device_destroyed");
    printf("image_memory_probe=%s rounds=%lu resident_mib=%lu wrong=%llu guard_violations=%llu gpu_tested=1 wrapper_tested=%d bcn_cases=%u shader=%s\n",
           total_wrong || total_guards ? "FAIL" : "PASS", rounds, resident,
           (unsigned long long)total_wrong, (unsigned long long)total_guards,
           !strncmp(props.deviceName, "Wrapper(", 8), bcn_cases, sample_shader);
    return total_wrong || total_guards ? 1 : 0;
}
#endif
