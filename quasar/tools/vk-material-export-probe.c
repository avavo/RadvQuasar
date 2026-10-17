/* SPDX-License-Identifier: MIT */
#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main
#include <math.h>

#define MATERIAL_CELL 32u
#define MATERIAL_PATTERNS 6u
#define MATERIAL_ALPHAS 3u
#define MATERIAL_ROWS 4u
static bool material_gpl;

static void material_check_capabilities(void)
{
    PFN_vkEnumerateDeviceExtensionProperties enumerate = (PFN_vkEnumerateDeviceExtensionProperties)
        gipa(inst, "vkEnumerateDeviceExtensionProperties");
    PFN_vkGetPhysicalDeviceFeatures2 features = (PFN_vkGetPhysicalDeviceFeatures2)
        gipa(inst, "vkGetPhysicalDeviceFeatures2");
    if (!enumerate || !features) exit(3);
    uint32_t count = 0;
    VKC(enumerate(phys, NULL, &count, NULL));
    VkExtensionProperties *extensions = calloc(count, sizeof(*extensions));
    if (!extensions) exit(1);
    VKC(enumerate(phys, NULL, &count, extensions));
    bool has_gpl = false, has_library = false;
    for (uint32_t i = 0; i < count; ++i) {
        has_gpl |= !strcmp(extensions[i].extensionName, VK_EXT_GRAPHICS_PIPELINE_LIBRARY_EXTENSION_NAME);
        has_library |= !strcmp(extensions[i].extensionName, VK_KHR_PIPELINE_LIBRARY_EXTENSION_NAME);
    }
    free(extensions);
    VkPhysicalDeviceShaderDemoteToHelperInvocationFeatures demote = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_DEMOTE_TO_HELPER_INVOCATION_FEATURES};
    VkPhysicalDeviceGraphicsPipelineLibraryFeaturesEXT library = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GRAPHICS_PIPELINE_LIBRARY_FEATURES_EXT,
        .pNext = &demote};
    VkPhysicalDeviceFeatures2 supported = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
        .pNext = has_gpl ? (void *)&library : (void *)&demote};
    features(phys, &supported);
    printf("CAP material demote=%u gpl_extension=%d pipeline_library=%d gpl_feature=%u\n",
           demote.shaderDemoteToHelperInvocation, has_gpl, has_library, library.graphicsPipelineLibrary);
    if (!demote.shaderDemoteToHelperInvocation ||
        (material_gpl && (!has_gpl || !has_library || !library.graphicsPipelineLibrary))) {
        printf("material_export_probe=SKIP unsupported_features\n");
        exit(3);
    }
}

static bool material_live(unsigned pattern, unsigned x, unsigned y)
{
    return pattern == 5 || (pattern < 4 && (((x >> pattern) ^ (y >> pattern)) & 1));
}

static float half_value(uint16_t bits)
{
    unsigned exponent = (bits >> 10) & 31u, fraction = bits & 1023u;
    float value = exponent == 31 ? (fraction ? NAN : INFINITY)
                : ldexpf(exponent ? 1.0f + fraction / 1024.0f : fraction / 1024.0f,
                         exponent ? (int)exponent - 15 : -14);
    return bits & 0x8000u ? -value : value;
}

static void material_texel(VkFormat format, const uint8_t *data, float value[4])
{
    if (format == VK_FORMAT_R16G16B16A16_SFLOAT) {
        uint16_t bits[4];
        memcpy(bits, data, sizeof(bits));
        for (unsigned k = 0; k < 4; ++k) value[k] = half_value(bits[k]);
    } else {
        for (unsigned k = 0; k < 4; ++k) value[k] = data[k] / 255.0f;
        if (format == VK_FORMAT_B8G8R8A8_UNORM) {
            float red = value[0]; value[0] = value[2]; value[2] = red;
        }
        if (format == VK_FORMAT_R8G8B8A8_SRGB)
            for (unsigned k = 0; k < 3; ++k)
                value[k] = value[k] <= 0.04045f ? value[k] / 12.92f
                    : powf((value[k] + 0.055f) / 1.055f, 2.4f);
    }
}

static void material_push(VkCommandBuffer cb, float red, float green, float blue,
                          float alpha, float depth, unsigned pattern)
{
    float pc[16] = {red, green, blue, alpha};
    pc[8] = (float)pattern;
    pc[12] = depth;
    push(cb, pc);
}

int main(int argc, char **argv)
{
    if (argc != 8 || (strcmp(argv[4], "kill") && strcmp(argv[4], "demote")) ||
        (strcmp(argv[5], "1") && strcmp(argv[5], "2")) ||
        (strcmp(argv[6], "implicit") && strcmp(argv[6], "explicit")) ||
        (strcmp(argv[7], "mono") && strcmp(argv[7], "gpl"))) {
        fprintf(stderr, "usage: %s <icd|system> <spv_dir> <rgba8|bgra8|srgb8|rgba16f> "
                        "<kill|demote> <1|2> <implicit|explicit> <mono|gpl>\n", argv[0]);
        return 2;
    }
    VkFormat format;
    if (!strcmp(argv[3], "rgba8")) format = VK_FORMAT_R8G8B8A8_UNORM;
    else if (!strcmp(argv[3], "bgra8")) format = VK_FORMAT_B8G8R8A8_UNORM;
    else if (!strcmp(argv[3], "srgb8")) format = VK_FORMAT_R8G8B8A8_SRGB;
    else if (!strcmp(argv[3], "rgba16f")) format = VK_FORMAT_R16G16B16A16_SFLOAT;
    else return 2;
    const unsigned targets = (unsigned)atoi(argv[5]);
    const bool gpl = !strcmp(argv[7], "gpl");
    material_gpl = gpl;
    probe_check_device_capabilities = material_check_capabilities;
    const unsigned write_depth = !strcmp(argv[6], "explicit");
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    probe_api_version = VK_API_VERSION_1_3;
    VkPhysicalDeviceShaderDemoteToHelperInvocationFeatures demote = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_DEMOTE_TO_HELPER_INVOCATION_FEATURES,
        .shaderDemoteToHelperInvocation = VK_TRUE};
    VkPhysicalDeviceGraphicsPipelineLibraryFeaturesEXT library = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GRAPHICS_PIPELINE_LIBRARY_FEATURES_EXT,
        .pNext = &demote, .graphicsPipelineLibrary = VK_TRUE};
    static const char *const extensions[] = {VK_KHR_PIPELINE_LIBRARY_EXTENSION_NAME,
                                           VK_EXT_GRAPHICS_PIPELINE_LIBRARY_EXTENSION_NAME};
    if (gpl) {
        probe_device_extensions = extensions;
        probe_device_extension_count = ARRAY_LEN(extensions);
    }
    probe_device_features = gpl ? (void *)&library : (void *)&demote;
    init_vulkan(argv[1]);
    printf("MATERIAL device=\"%s\" format=%s shader=%s targets=%u depth=%s link=%s\n",
           props.deviceName, argv[3], argv[4], targets, argv[6], argv[7]);
    const VkFormatFeatureFlags required = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT |
        VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT | VK_FORMAT_FEATURE_TRANSFER_SRC_BIT;
    if ((fmt_features(format, false) & required) != required ||
        !(fmt_features(VK_FORMAT_D32_SFLOAT, false) & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)) {
        printf("material_export_probe=SKIP unsupported_format\n");
        return 3;
    }
    const unsigned columns = MATERIAL_PATTERNS * MATERIAL_ALPHAS;
    const unsigned width = columns * MATERIAL_CELL, height = MATERIAL_ROWS * MATERIAL_CELL;
    Img colors[2];
    VkImageView views[3];
    RpDesc rd = {.ncolor = targets, .depth = VK_FORMAT_D32_SFLOAT};
    for (unsigned i = 0; i < targets; ++i) {
        colors[i] = img_new(format, width, height, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
        views[i] = colors[i].view;
        rd.color[i] = format;
    }
    Img depth = img_new(rd.depth, width, height, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_DS);
    views[targets] = depth.view;
    VkRenderPass rp = rp_new(&rd);
    VkFramebuffer fb = fb_new(rp, targets + 1, views, width, height);
    VkClearValue clear[3];
    const float background[4] = {0.125f, 0.25f, 0.5f, 0.75f};
    for (unsigned i = 0; i < targets; ++i) memcpy(clear[i].color.float32, background, sizeof(background));
    clear[targets].depthStencil = (VkClearDepthStencilValue){1.0f, 0};
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp, fb, width, height, targets + 1, clear);
    char cut_shader[64], plain_shader[64];
    snprintf(cut_shader, sizeof(cut_shader), "material-%s-%u-%u.frag", argv[4], targets, write_depth);
    snprintf(plain_shader, sizeof(plain_shader), "material-plain-%u-%u.frag", targets, write_depth);
    VkPipeline leaf[MATERIAL_ROWS];
    for (unsigned row = 0; row < MATERIAL_ROWS; ++row) {
        PipeDesc pd = pipe_defaults(rp, "fstri.vert", cut_shader, targets);
        pd.vertex_library = gpl;
        pd.depth_test = pd.depth_write = row != 0;
        for (unsigned t = 0; t < targets; ++t) {
            if (row == 2) pd.blend[t].colorWriteMask = 0;
            if (row == 3)
                blend_set(&pd.blend[t], VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                          VK_BLEND_OP_ADD, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                          VK_BLEND_OP_ADD);
        }
        leaf[row] = pipe_new(&pd);
    }
    PipeDesc plain = pipe_defaults(rp, "fstri.vert", plain_shader, targets);
    plain.vertex_library = gpl;
    plain.depth_test = plain.depth_write = true;
    VkPipeline behind = pipe_new(&plain);
    plain.depth_write = false;
    plain.depth_op = VK_COMPARE_OP_EQUAL;
    VkPipeline equal = pipe_new(&plain);
    static const float alpha_values[MATERIAL_ALPHAS] = {0.0f, 0.5f, 1.0f};
    for (unsigned row = 0; row < MATERIAL_ROWS; ++row)
        for (unsigned column = 0; column < columns; ++column) {
            const unsigned pattern = column % MATERIAL_PATTERNS;
            const float alpha = alpha_values[column / MATERIAL_PATTERNS];
            rect(cb, column * MATERIAL_CELL, row * MATERIAL_CELL, MATERIAL_CELL, MATERIAL_CELL);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, leaf[row]);
            material_push(cb, 0.75f, 0.5f, 0.25f, alpha, 0.5f, pattern);
            vkCmdDraw(cb, 3, 1, 0, 0);
            if (row == 2) {
                vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, equal);
                vkCmdDraw(cb, 3, 1, 0, 0);
            }
            if (row != 0) {
                vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, behind);
                material_push(cb, 1.0f, 0.0f, 0.0f, 1.0f, 0.75f, 5);
                vkCmdDraw(cb, 3, 1, 0, 0);
            }
        }
    vkCmdEndRenderPass(cb);
    const unsigned bytes_per_pixel = format == VK_FORMAT_R16G16B16A16_SFLOAT ? 8 : 4;
    Buf results[2];
    VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                             .imageExtent = {width, height, 1}};
    for (unsigned t = 0; t < targets; ++t) {
        results[t] = buf_new((VkDeviceSize)width * height * bytes_per_pixel, 0);
        vkCmdCopyImageToBuffer(cb, colors[t].img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, results[t].buf, 1, &copy);
    }
    Buf z_result = buf_new((VkDeviceSize)width * height * sizeof(float), 0);
    copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    vkCmdCopyImageToBuffer(cb, depth.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, z_result.buf, 1, &copy);
    mem_barrier(cb);
    cb_submit(cb);
    unsigned failed = 0;
    static const char *const rows[] = {"color", "depth", "prepass", "blend_depth"};
    for (unsigned row = 0; row < MATERIAL_ROWS; ++row)
        for (unsigned column = 0; column < columns; ++column) {
            const unsigned pattern = column % MATERIAL_PATTERNS;
            const float alpha = alpha_values[column / MATERIAL_PATTERNS];
            unsigned bad_color = 0, bad_depth = 0;
            char first[256] = "";
            for (unsigned y = row * MATERIAL_CELL; y < (row + 1) * MATERIAL_CELL; ++y)
                for (unsigned x = column * MATERIAL_CELL; x < (column + 1) * MATERIAL_CELL; ++x) {
                    const size_t pixel = (size_t)y * width + x;
                    const bool live = material_live(pattern, x, y);
                    float expected_z = row == 0 ? 1.0f : live ? 0.5f : 0.75f;
                    float actual_z;
                    memcpy(&actual_z, z_result.map + pixel * sizeof(float), sizeof(float));
                    const bool z_bad = !isfinite(actual_z) || fabsf(actual_z - expected_z) > 0.00001f;
                    if (z_bad && !first[0])
                        snprintf(first, sizeof(first), " first_depth=(%u,%u,%.6f,want=%.6f)",
                                 x, y, actual_z, expected_z);
                    bad_depth += z_bad;
                    for (unsigned t = 0; t < targets; ++t) {
                        float expected[4], actual[4];
                        const float source[4] = {t ? 0.25f : 0.75f, 0.5f, t ? 0.75f : 0.25f, alpha};
                        for (unsigned k = 0; k < 4; ++k) {
                            if (!live) expected[k] = row == 0 ? background[k]
                                : k == 3 || k == (t ? 2u : 0u) ? 1.0f : 0.0f;
                            else if (row == 3) expected[k] = source[k] * (k == 3 ? 1.0f : alpha)
                                + background[k] * (1.0f - alpha);
                            else expected[k] = source[k];
                        }
                        material_texel(format, results[t].map + pixel * bytes_per_pixel, actual);
                        const float tolerance = format == VK_FORMAT_R16G16B16A16_SFLOAT ? 0.001f : 2.01f / 255.0f;
                        bool bad = false;
                        for (unsigned k = 0; k < 4; ++k)
                            bad |= !isfinite(actual[k]) || fabsf(actual[k] - expected[k]) > tolerance;
                        if (bad && !first[0])
                            snprintf(first, sizeof(first), " first_color=(%u,%u,mrt=%u) "
                                "got=(%.5f,%.5f,%.5f,%.5f) want=(%.5f,%.5f,%.5f,%.5f)",
                                x, y, t, actual[0], actual[1], actual[2], actual[3],
                                expected[0], expected[1], expected[2], expected[3]);
                        bad_color += bad;
                    }
                }
            failed += bad_color || bad_depth;
            printf("MATERIALCASE row=%s pattern=%u alpha=%.1f result=%s bad_color=%u bad_depth=%u%s\n",
                   rows[row], pattern, alpha, bad_color || bad_depth ? "FAIL" : "PASS", bad_color, bad_depth, first);
        }
    printf("material_export_probe=%s cases=%u failed=%u\n", failed ? "FAIL" : "PASS",
           MATERIAL_ROWS * columns, failed);
    return failed ? 1 : 0;
}
