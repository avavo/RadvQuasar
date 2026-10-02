#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main

#define LAYOUT_FUNCS(X) X(vkCreateFence) X(vkWaitForFences) X(vkDestroyFence) \
    X(vkFreeCommandBuffers) X(vkDestroyImageView) X(vkDestroyImage) \
    X(vkDestroyBuffer) X(vkUnmapMemory) X(vkFreeMemory) X(vkDestroyPipeline) \
    X(vkDestroyFramebuffer) X(vkDestroyRenderPass) X(vkDestroySampler) \
    X(vkResetDescriptorPool) X(vkDestroyDevice) X(vkGetImageSubresourceLayout)
#define LAYOUT_DECL(n) static PFN_##n n;
LAYOUT_FUNCS(LAYOUT_DECL)
static PFN_vkGetPhysicalDeviceImageFormatProperties vkGetPhysicalDeviceImageFormatProperties;
static uint64_t wrong_total, guard_total;
static unsigned checked, skipped;

static void complete(VkCommandBuffer cb)
{
    VkFenceCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence;
    VKC(vkCreateFence(dev, &ci, NULL, &fence));
    VKC(vkEndCommandBuffer(cb));
    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                      .commandBufferCount = 1, .pCommandBuffers = &cb};
    VKC(vkQueueSubmit(queue, 1, &si, fence));
    VKC(vkWaitForFences(dev, 1, &fence, VK_TRUE, 10000000000ull));
    vkDestroyFence(dev, fence, NULL);
    vkFreeCommandBuffers(dev, cpool, 1, &cb);
}

static uint32_t expected_pixel(uint32_t x, uint32_t y)
{
    return 0xff000000u | ((x * 13u) & 255u) | (((y * 17u) & 255u) << 8) |
           (((x ^ y) & 255u) << 16);
}

static uint32_t raw_pixel(uint32_t value, VkFormat format)
{
    if (format == VK_FORMAT_B8G8R8A8_UNORM)
        return (value & 0xff00ff00u) | ((value & 255u) << 16) | ((value >> 16) & 255u);
    return value;
}

static void verify(const char *path, const uint8_t *bytes, uint64_t pitch,
                   uint32_t w, uint32_t h, VkFormat format)
{
    uint64_t wrong = 0;
    uint32_t first = 0, want_first = 0, got_first = 0;
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++) {
            uint32_t got, want = raw_pixel(expected_pixel(x, y), format);
            memcpy(&got, bytes + y * pitch + x * 4, 4);
            if (got != want) {
                if (!wrong) { first = y * w + x; want_first = want; got_first = got; }
                wrong++;
            }
        }
    printf("LAYOUT path=%s size=%ux%u format=%d pitch=%llu wrong=%llu first=%u expected=0x%08x actual=0x%08x\n",
           path, w, h, format, (unsigned long long)pitch, (unsigned long long)wrong,
           first, want_first, got_first);
    checked++;
    wrong_total += wrong;
}

static void read_check(const char *path, Img *image, VkImageLayout from)
{
    size_t size = (size_t)image->w * image->h * 4;
    Buf rb = buf_new(size + 512, 0);
    memset(rb.map, 0xa5, size + 512);
    VkCommandBuffer cb = cb_begin();
    barrier(cb, image, from, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    VkBufferImageCopy copy = {.bufferOffset = 256,
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .imageExtent = {image->w, image->h, 1}};
    vkCmdCopyImageToBuffer(cb, image->img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &copy);
    barrier(cb, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, from);
    mem_barrier(cb);
    complete(cb);
    verify(path, rb.map + 256, image->w * 4, image->w, image->h, image->fmt);
    uint64_t guards = 0;
    for (size_t i = 0; i < 256; i++)
        guards += (rb.map[i] != 0xa5) + (rb.map[256 + size + i] != 0xa5);
    printf("GUARDS path=%s guard_violations=%llu\n", path, (unsigned long long)guards);
    guard_total += guards;
    vkUnmapMemory(dev, rb.mem);
    vkDestroyBuffer(dev, rb.buf, NULL);
    vkFreeMemory(dev, rb.mem, NULL);
}

static bool make_image(Img *im, VkFormat format, VkImageTiling tiling,
                       VkImageUsageFlags usage, uint32_t w, uint32_t h, bool offset)
{
    VkImageFormatProperties cap;
    VkResult result = vkGetPhysicalDeviceImageFormatProperties(phys, format, VK_IMAGE_TYPE_2D,
                                                              tiling, usage, 0, &cap);
    if (result == VK_ERROR_FORMAT_NOT_SUPPORTED) {
        printf("SKIP format=%d tiling=%d usage=0x%x\n", format, tiling, usage);
        skipped++;
        return false;
    }
    VKC(result);
    *im = (Img){.fmt = format, .w = w, .h = h, .d = 1, .mips = 1, .layers = 1,
                .samples = VK_SAMPLE_COUNT_1_BIT, .aspect = VK_IMAGE_ASPECT_COLOR_BIT};
    VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D, .format = format, .extent = {w, h, 1},
        .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = tiling, .usage = usage, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    VKC(vkCreateImage(dev, &ci, NULL, &im->img));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(dev, im->img, &req);
    VkDeviceSize bind = offset ? (65536 + req.alignment - 1) / req.alignment * req.alignment : 0;
    req.size += bind;
    im->mem = mem_alloc(req, tiling == VK_IMAGE_TILING_LINEAR ?
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT : 0,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VKC(vkBindImageMemory(dev, im->img, im->mem, bind));
    VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = im->img, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = format,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    VKC(vkCreateImageView(dev, &vi, NULL, &im->view));
    im->sview = im->view;
    printf("CREATE size=%ux%u format=%d tiling=%d usage=0x%x bind_offset=%llu allocation=%llu\n",
           w, h, format, tiling, usage, (unsigned long long)bind, (unsigned long long)req.size);
    return true;
}

static void release_image(Img *im)
{
    vkDestroyImageView(dev, im->view, NULL);
    vkDestroyImage(dev, im->img, NULL);
    vkFreeMemory(dev, im->mem, NULL);
}

static void linear_cpu_check(const char *path, Img *image, VkDeviceSize bind)
{
    VkCommandBuffer cb = cb_begin();
    VkImageMemoryBarrier dep = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT,
        .oldLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, .newLayout = VK_IMAGE_LAYOUT_GENERAL,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image->img, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_HOST_BIT,
                         0, 0, NULL, 0, NULL, 1, &dep);
    complete(cb);
    VkImageSubresource sub = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0};
    VkSubresourceLayout layout;
    vkGetImageSubresourceLayout(dev, image->img, &sub, &layout);
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(dev, image->img, &req);
    if (layout.offset + (image->h - 1) * layout.rowPitch + image->w * 4 > req.size) {
        printf("FAIL linear layout outside memory requirements\n");
        exit(1);
    }
    uint8_t *map;
    VKC(vkMapMemory(dev, image->mem, 0, VK_WHOLE_SIZE, 0, (void **)&map));
    verify(path, map + bind + layout.offset, layout.rowPitch, image->w, image->h, image->fmt);
    vkUnmapMemory(dev, image->mem);
    cb = cb_begin();
    barrier(cb, image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    complete(cb);
}

static VkDeviceSize image_bind_offset(Img *image)
{
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(dev, image->img, &req);
    return (65536 + req.alignment - 1) / req.alignment * req.alignment;
}

static void upload(Img *image)
{
    uint32_t pitch = image->w + 8;
    Buf b = buf_new(256 + (VkDeviceSize)pitch * image->h * 4, 0);
    for (uint32_t y = 0; y < image->h; y++)
        for (uint32_t x = 0; x < image->w; x++) {
            uint32_t value = raw_pixel(expected_pixel(x, y), image->fmt);
            memcpy(b.map + 256 + ((size_t)y * pitch + x) * 4, &value, 4);
        }
    VkCommandBuffer cb = cb_begin();
    barrier(cb, image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy copy = {.bufferOffset = 256, .bufferRowLength = pitch,
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .imageExtent = {image->w, image->h, 1}};
    vkCmdCopyBufferToImage(cb, b.buf, image->img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
    barrier(cb, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    complete(cb);
    vkUnmapMemory(dev, b.mem);
    vkDestroyBuffer(dev, b.buf, NULL);
    vkFreeMemory(dev, b.mem, NULL);
}

static void sample_to(Img *src, Img *dst, VkSampler sampler)
{
    RpDesc desc = {.ncolor = 1, .color = {dst->fmt},
                  .color_final = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkRenderPass rp = rp_new(&desc);
    VkFramebuffer fb = fb_new(rp, 1, &dst->view, dst->w, dst->h);
    PipeDesc pd = pipe_defaults(rp, "fstri.vert", "tex.frag", 1);
    VkPipeline pipe = pipe_new(&pd);
    VkClearValue cv = {.color = {{0, 0, 0, 1}}};
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp, fb, dst->w, dst->h, 1, &cv);
    rect(cb, 0, 0, dst->w, dst->h);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
    ds_bind(cb, ds_new(src->view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    float pc[16] = {0, 0, 1.0f / dst->w, 1.0f / dst->h};
    push(cb, pc);
    vkCmdDraw(cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(cb);
    complete(cb);
    VKC(vkResetDescriptorPool(dev, dpool, 0));
    vkDestroyPipeline(dev, pipe, NULL);
    vkDestroyFramebuffer(dev, fb, NULL);
    vkDestroyRenderPass(dev, rp, NULL);
}

static void shared_round(VkSampler sampler)
{
    const uint32_t sizes[][2] = {{640, 480}, {64, 64}, {257, 129}, {1920, 1080}};
    Img images[4];
    VkDeviceSize binds[4], total = 65536;
    uint32_t bits = ~0u;
    for (unsigned i = 0; i < ARRAY_LEN(images); i++) {
        VkFormat format = (i == 0 || i == 2) ? VK_FORMAT_B8G8R8A8_UNORM : VK_FORMAT_R8G8B8A8_UNORM;
        images[i] = (Img){.fmt = format, .w = sizes[i][0], .h = sizes[i][1], .d = 1,
            .mips = 1, .layers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .aspect = VK_IMAGE_ASPECT_COLOR_BIT};
        VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .imageType = VK_IMAGE_TYPE_2D, .format = format,
            .extent = {sizes[i][0], sizes[i][1], 1}, .mipLevels = 1, .arrayLayers = 1,
            .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = i == 0 ? VK_IMAGE_TILING_LINEAR : VK_IMAGE_TILING_OPTIMAL,
            .usage = U_TEX | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
        VkImageFormatProperties cap;
        VkResult result = vkGetPhysicalDeviceImageFormatProperties(phys, format, ci.imageType,
            ci.tiling, ci.usage, ci.flags, &cap);
        if (result == VK_ERROR_FORMAT_NOT_SUPPORTED) {
            printf("SKIP shared_mixed format=%d tiling=%d\n", format, ci.tiling);
            skipped++;
            for (unsigned j = 0; j < i; j++) vkDestroyImage(dev, images[j].img, NULL);
            return;
        }
        VKC(result);
        VKC(vkCreateImage(dev, &ci, NULL, &images[i].img));
        VkMemoryRequirements req;
        vkGetImageMemoryRequirements(dev, images[i].img, &req);
        VkDeviceSize align = req.alignment > props.limits.bufferImageGranularity ?
                             req.alignment : props.limits.bufferImageGranularity;
        total = (total + align - 1) / align * align;
        binds[i] = total;
        total += req.size;
        bits &= req.memoryTypeBits;
    }
    bool supported = false;
    const VkMemoryPropertyFlags host = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    for (unsigned i = 0; i < memprops.memoryTypeCount; i++)
        supported |= (bits & (1u << i)) && (memprops.memoryTypes[i].propertyFlags & host) == host;
    if (!supported) {
        printf("SKIP shared_mixed no_common_coherent_memory=1\n");
        skipped++;
        for (unsigned i = 0; i < ARRAY_LEN(images); i++) vkDestroyImage(dev, images[i].img, NULL);
        return;
    }
    VkMemoryRequirements shared = {.size = total, .memoryTypeBits = bits};
    VkDeviceMemory memory = mem_alloc(shared, host, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    for (unsigned i = 0; i < ARRAY_LEN(images); i++) {
        images[i].mem = memory;
        VKC(vkBindImageMemory(dev, images[i].img, memory, binds[i]));
        VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = images[i].img, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = images[i].fmt,
            .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
        VKC(vkCreateImageView(dev, &vi, NULL, &images[i].view));
        printf("SHARED image=%u bind=%llu total=%llu granularity=%llu\n", i,
               (unsigned long long)binds[i], (unsigned long long)total,
               (unsigned long long)props.limits.bufferImageGranularity);
    }
    for (unsigned i = 0; i < ARRAY_LEN(images); i++) upload(&images[i]);
    for (unsigned i = 0; i < ARRAY_LEN(images); i++) {
        read_check("shared_upload", &images[i], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (i == 0) linear_cpu_check("shared_linear_cpu", &images[i], binds[i]);
        Img dst;
        if (make_image(&dst, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_TILING_OPTIMAL,
                       U_RT | VK_IMAGE_USAGE_SAMPLED_BIT, images[i].w, images[i].h, false)) {
            sample_to(&images[i], &dst, sampler);
            read_check("shared_sample", &dst, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            release_image(&dst);
        }
    }
    for (unsigned i = 0; i < ARRAY_LEN(images); i++) {
        vkDestroyImageView(dev, images[i].view, NULL);
        vkDestroyImage(dev, images[i].img, NULL);
    }
    vkFreeMemory(dev, memory, NULL);
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 4) return 2;
    const char *name = argv[3];
    bool linear = !strcmp(name, "linear_rgba") || !strcmp(name, "linear_bgra");
    bool linear_rt = !strcmp(name, "linear_render");
    bool bgra = !strcmp(name, "optimal_bgra") || !strcmp(name, "linear_bgra");
    bool rt_sample = !strcmp(name, "render_sample");
    bool shared = !strcmp(name, "shared_mixed");
    if (!linear && !linear_rt && !bgra && !rt_sample && !shared && strcmp(name, "optimal_rgba")) return 2;
    spv_dir = argv[2];
    init_vulkan(argv[1]);
#define LAYOUT_LOAD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    LAYOUT_FUNCS(LAYOUT_LOAD)
    vkGetPhysicalDeviceImageFormatProperties = (PFN_vkGetPhysicalDeviceImageFormatProperties)
        gipa(inst, "vkGetPhysicalDeviceImageFormatProperties");
    if (!vkGetPhysicalDeviceImageFormatProperties) return 1;
    VkSampler sampler = smp_simple(VK_FILTER_NEAREST);
    if (shared) shared_round(sampler);
    const uint32_t sizes[][2] = {{64, 64}, {257, 129}, {640, 480}, {1280, 720}, {1920, 1080}};
    for (unsigned i = 0; !shared && i < ARRAY_LEN(sizes); i++) {
        uint32_t w = sizes[i][0], h = sizes[i][1];
        Img texture, target;
        if (!make_image(&texture, bgra ? VK_FORMAT_B8G8R8A8_UNORM : VK_FORMAT_R8G8B8A8_UNORM,
                        linear ? VK_IMAGE_TILING_LINEAR : VK_IMAGE_TILING_OPTIMAL,
                        U_TEX | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, w, h, true)) continue;
        upload(&texture);
        read_check("upload", &texture, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (linear) linear_cpu_check("linear_upload_cpu", &texture, image_bind_offset(&texture));
        if (!make_image(&target, VK_FORMAT_R8G8B8A8_UNORM,
                        linear_rt ? VK_IMAGE_TILING_LINEAR : VK_IMAGE_TILING_OPTIMAL,
                        U_RT | VK_IMAGE_USAGE_SAMPLED_BIT, w, h, true)) {
            release_image(&texture);
            continue;
        }
        sample_to(&texture, &target, sampler);
        read_check("sample", &target, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (linear_rt) linear_cpu_check("linear_render_cpu", &target, image_bind_offset(&target));
        if (rt_sample) {
            Img second;
            if (make_image(&second, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_TILING_OPTIMAL,
                           U_RT | VK_IMAGE_USAGE_SAMPLED_BIT, w, h, false)) {
                sample_to(&target, &second, sampler);
                read_check("render_to_sample", &second, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                release_image(&second);
            }
        }
        release_image(&target);
        release_image(&texture);
    }
    vkDestroySampler(dev, sampler, NULL);
    vkDestroyDevice(dev, NULL);
    printf("image_layout_probe=%s case=%s checked=%u skipped=%u wrong=%llu guard_violations=%llu gpu_tested=1 game_tested=0\n",
           wrong_total || guard_total ? "FAIL" : checked ? "PASS" : "SKIP", name, checked, skipped,
           (unsigned long long)wrong_total, (unsigned long long)guard_total);
    return wrong_total || guard_total ? 1 : checked ? 0 : 3;
}
