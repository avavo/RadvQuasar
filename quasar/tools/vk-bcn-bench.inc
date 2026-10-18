static void bcn_bench(VkFormat format, const char *name, bool draw)
{
    bool bc6 = format == VK_FORMAT_BC6H_UFLOAT_BLOCK || format == VK_FORMAT_BC6H_SFLOAT_BLOCK;
    bool floating = pattern_signed(format) || bc6;
    if (format != VK_FORMAT_BC4_UNORM_BLOCK && format != VK_FORMAT_BC5_UNORM_BLOCK && format != VK_FORMAT_BC7_UNORM_BLOCK && !floating) exit(2);
    PFN_vkCreateQueryPool create = (PFN_vkCreateQueryPool)vkGetDeviceProcAddr(dev, "vkCreateQueryPool");
    PFN_vkDestroyQueryPool destroy = (PFN_vkDestroyQueryPool)vkGetDeviceProcAddr(dev, "vkDestroyQueryPool");
    PFN_vkCmdResetQueryPool reset = (PFN_vkCmdResetQueryPool)vkGetDeviceProcAddr(dev, "vkCmdResetQueryPool");
    PFN_vkCmdWriteTimestamp stamp = (PFN_vkCmdWriteTimestamp)vkGetDeviceProcAddr(dev, "vkCmdWriteTimestamp");
    PFN_vkGetQueryPoolResults results = (PFN_vkGetQueryPoolResults)vkGetDeviceProcAddr(dev, "vkGetQueryPoolResults");
    if (!create || !destroy || !reset || !stamp || !results) exit(1);
    uint32_t family_count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(phys, &family_count, NULL);
    VkQueueFamilyProperties *families = calloc(family_count, sizeof(*families));
    if (!families || qfam >= family_count) exit(1);
    vkGetPhysicalDeviceQueueFamilyProperties(phys, &family_count, families);
    unsigned bits = families[qfam].timestampValidBits;
    free(families);
    if (!bits) exit(3);
    const unsigned w = 512, h = 512, repeats = draw ? 256 : 64;
    unsigned bytes = block_size(format), cols = w / 4, rows = h / 4;
    Buf upload = buf_new((VkDeviceSize)cols * rows * bytes, 0);
    size_t pixel_bytes = (size_t)w * h * (floating ? 16 : 4);
    uint8_t *expected = malloc(pixel_bytes);
    if (!expected) exit(1);
    const char *captured = getenv("BCN_BENCH_BLOCKS");
    if (captured) {
        FILE *file = fopen(captured, "rb");
        if (!file) exit(1);
        size_t count = fread(upload.map, bytes, cols * rows, file);
        int error = ferror(file), closed = fclose(file);
        if (count != cols * rows || error || closed) exit(1);
        printf("bcn_bench_input=CAPTURED path=%s blocks=%u\n", captured, cols * rows);
    }
    rng_state = 0x12345678;
    for (unsigned by = 0; by < rows; by++) for (unsigned bx = 0; bx < cols; bx++) {
        uint8_t *block = upload.map + ((size_t)by * cols + bx) * bytes;
        if (!captured) make_block(block, format, by * cols + bx);
        union {float hdr[64];uint8_t bytes[256];} decoded;
        if (bc6) decompress_rgb_float(4, 4, block, 16, decoded.hdr, 64, format == VK_FORMAT_BC6H_SFLOAT_BLOCK);
        else if (floating) decode_signed_float(block, format, decoded.hdr);
        else decode_block(block, format, decoded.bytes);
        for (unsigned y = 0; y < 4; y++) for (unsigned x = 0; x < 4; x++)
            memcpy(expected + ((size_t)(by * 4 + y) * w + bx * 4 + x) * (floating ? 16 : 4),
                decoded.bytes + (y * 4 + x) * (floating ? 16 : 4), floating ? 16 : 4);
    }
    Img image = img_new(format, w, h, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
    struct timespec cold_begin, cold_recorded, cold_finished;
    clock_gettime(CLOCK_MONOTONIC, &cold_begin);
    VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {w, h, 1}};
    VkCommandBuffer cb = cb_begin();
    barrier(cb, &image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
    vkCmdCopyBufferToImage(cb, upload.buf, image.img, VK_IMAGE_LAYOUT_GENERAL, 1, &region);
    clock_gettime(CLOCK_MONOTONIC, &cold_recorded);
    finish(cb);
    clock_gettime(CLOCK_MONOTONIC, &cold_finished);
    double cold_record_ms = (cold_recorded.tv_sec-cold_begin.tv_sec)*1000.0 +
                           (cold_recorded.tv_nsec-cold_begin.tv_nsec)/1000000.0;
    double cold_total_ms = (cold_finished.tv_sec-cold_begin.tv_sec)*1000.0 +
                          (cold_finished.tv_nsec-cold_begin.tv_nsec)/1000000.0;
    printf("bcn_cold_upload format=%s record_ms=%.6f total_ms=%.6f\n", name, cold_record_ms, cold_total_ms);
    VkQueryPoolCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 2};
    VkQueryPool queries;
    VKC(create(dev, &qi, NULL, &queries));
    struct timespec a, b, c;
    cb = cb_begin();
    reset(cb, queries, 0, 2);
    if (!draw) {
        clock_gettime(CLOCK_MONOTONIC, &a);
        stamp(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, queries, 0);
        for (unsigned i = 0; i < repeats; i++) {
            mem_barrier(cb);
            vkCmdCopyBufferToImage(cb, upload.buf, image.img, VK_IMAGE_LAYOUT_GENERAL, 1, &region);
        }
        stamp(cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, queries, 1);
        clock_gettime(CLOCK_MONOTONIC, &b);
    }
    finish(cb);
    if (!draw) clock_gettime(CLOCK_MONOTONIC, &c);
    cb = cb_begin();
    barrier(cb, &image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    finish(cb);
    VkSampler sampler = smp_simple(VK_FILTER_NEAREST);
    Target target = target_begin(floating ? VK_FORMAT_R32G32B32A32_SFLOAT : VK_FORMAT_R8G8B8A8_UNORM, w, h);
    PipeDesc pd = pipe_defaults(target.rp, "fstri.vert", "tex.frag", 1);
    VkPipeline pipeline = pipe_new(&pd);
    vkCmdBindPipeline(target.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    ds_bind(target.cb, ds_new(image.view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    float pc[16] = {0, 0, 1.0f/w, 1.0f/h, 0, 0, 0, 1};
    push(target.cb, pc);
    if (draw) {
        clock_gettime(CLOCK_MONOTONIC, &a);
        stamp(target.cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, queries, 0);
        for (unsigned y = 0; y < h; y += 32) for (unsigned x = 0; x < w; x += 32) {
            VkRect2D scissor = {{(int32_t)x, (int32_t)y}, {32, 32}};
            vkCmdSetScissor(target.cb, 0, 1, &scissor);
            vkCmdDraw(target.cb, 3, 1, 0, 0);
        }
    } else vkCmdDraw(target.cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(target.cb);
    if (draw) {
        stamp(target.cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, queries, 1);
        clock_gettime(CLOCK_MONOTONIC, &b);
    }
    finish(target.cb);
    if (draw) clock_gettime(CLOCK_MONOTONIC, &c);
    uint64_t ticks[2];
    VKC(results(dev, queries, 0, 2, sizeof(ticks), ticks, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
    uint64_t elapsed = ticks[1] - ticks[0];
    if (bits < 64) elapsed &= (1ull << bits) - 1;
    double gpu_ms = elapsed * (double)props.limits.timestampPeriod / 1000000.0;
    double record_ms = (b.tv_sec-a.tv_sec)*1000.0 + (b.tv_nsec-a.tv_nsec)/1000000.0;
    double submit_ms = (c.tv_sec-b.tv_sec)*1000.0 + (c.tv_nsec-b.tv_nsec)/1000000.0;
    Buf readback = buf_new(pixel_bytes + 512, 0);
    read_image(&target.rt, &readback, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    unsigned wrong = 0, guards = 0;
    for (size_t p = 0; p < (size_t)w * h; p++) {
        bool bad = false;
        for (unsigned ch = 0; ch < 4; ch++) {
            if (floating) {
                float got = ((float *)(readback.map+256))[p*4+ch];
                bad |= !isfinite(got) || fabsf(got - ((float *)expected)[p*4+ch]) > 0.0000002f;
            } else bad |= abs((int)readback.map[256+p*4+ch] - expected[p*4+ch]) > 1;
        }
        wrong += bad;
    }
    for (unsigned i = 0; i < 256; i++) guards += readback.map[i] != 0xa5 || readback.map[256+pixel_bytes+i] != 0xa5;
    const char *pixel_path = getenv("BCN_BENCH_PIXELS");
    if (pixel_path) {
        FILE *file = fopen(pixel_path, "wb");
        if (!file || fwrite(readback.map + 256, 1, pixel_bytes, file) != pixel_bytes) exit(1);
        fclose(file);
    }
    if (floating) printf("bcn_bench_pixel0_float actual=%.9g,%.9g,%.9g,%.9g expected=%.9g,%.9g,%.9g,%.9g\n",((float *)(readback.map+256))[0],((float *)(readback.map+256))[1],((float *)(readback.map+256))[2],((float *)(readback.map+256))[3],((float *)expected)[0],((float *)expected)[1],((float *)expected)[2],((float *)expected)[3]);
    else printf("bcn_bench_pixel0 actual=%u,%u,%u,%u expected=%u,%u,%u,%u\n",
        readback.map[256], readback.map[257], readback.map[258], readback.map[259],
        expected[0], expected[1], expected[2], expected[3]);
    printf("bcn_bench=%s mode=%s format=%s size=%ux%u repeats=%u gpu_ms=%.6f gpu_ms_per_operation=%.6f record_ms=%.6f submit_wait_ms=%.6f wrong=%u guard_violations=%u gpu_tested=1 game_tested=0\n",
        wrong || guards ? "FAIL" : "PASS", draw ? "draw" : "upload", name, w, h, repeats, gpu_ms, gpu_ms/repeats, record_ms, submit_ms, wrong, guards);
    total_wrong += wrong; total_guards += guards;
    free(expected);
    destroy(dev, queries, NULL);
    vkDestroyPipeline(dev, pipeline, NULL);
    vkDestroyFramebuffer(dev, target.fb, NULL);
    vkDestroyRenderPass(dev, target.rp, NULL);
    vkDestroySampler(dev, sampler, NULL);
    drop_image(&target.rt); drop_image(&image); drop_buffer(&readback); drop_buffer(&upload);
}
