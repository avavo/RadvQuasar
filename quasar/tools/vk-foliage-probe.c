/* Quasar: alpha-tested foliage. Far Cry 2 (DXVK d3d9) and other games draw leaf cards as opaque
 * squares on the Xclipse 940, the texture's holes are not cut out.
 *
 *   vk-foliage-probe <icd.so|system> <spv_dir> [nogpl]
 *
 * Each 32x32 cell draws a 4x4-pixel checker of alpha 1 (leaf) and alpha 0 (hole) over an opaque
 * black clear, using one of the ways games cut out leaves: GLSL discard (OpKill), demote (what
 * DXVK emits for alpha test and HLSL clip()), demote followed by a derivative, demote behind a
 * compare op read from state (DXVK d3d9 alpha test), alpha-to-coverage at 1x, and the same
 * through graphics pipeline libraries (DXVK's fast-link path). Every pixel is checked: leaf
 * pixels must hold the cell colour and hole pixels must stay black. */
#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main
#include <math.h>
#pragma clang diagnostic ignored "-Wmissing-field-initializers"

typedef struct {
    const char *name, *fs;
    bool a2c, lib;
    uint8_t rgb[3];
    int spec; /* 0 none, 1 = (op, ref) constants, 2 = packed uint, 3 = DXVK (op, precision) */
    int ramp; /* 0 = checker cells; 1 = alpha ramp, DXVK alpha test GEQUAL 128 at precision ramp-1 */
} Cell;

static const Cell CELLS[] = {
    {"kill", "leaf-kill.frag", false, false, {0, 255, 0}, 0},
    {"demote", "leaf-demote.frag", false, false, {0, 0, 255}, 0},
    {"demote_deriv", "leaf-demote-deriv.frag", false, false, {0, 255, 255}, 0},
    {"demote_op", "leaf-demote-op.frag", false, false, {255, 0, 255}, 0},
    {"a2c_1x", "leaf-a2c.frag", true, false, {255, 255, 0}, 0},
    {"demote_spec", "leaf-demote-spec.frag", false, false, {255, 128, 0}, 1},
    {"demote_specpack", "leaf-demote-specpack.frag", false, false, {128, 255, 0}, 2},
    {"kill_gpl", "leaf-kill.frag", false, true, {0, 255, 0}, 0},
    {"demote_gpl", "leaf-demote.frag", false, true, {0, 0, 255}, 0},
    {"a2c_1x_gpl", "leaf-a2c.frag", true, true, {255, 255, 0}, 0},
    {"demote_spec_gpl", "leaf-demote-spec.frag", false, true, {255, 128, 0}, 1},
    {"demote_specpack_gpl", "leaf-demote-specpack.frag", false, true, {128, 255, 0}, 2},
    /* Exact DXVK 2.3.1 alpha test; ramp = precision + 1 (precision 0 = 8-bit RT, 7 = 16F, 15 = float). */
    {"dxvk_spec_p0", "leaf-dxvk-spec.frag", false, false, {255, 64, 64}, 3, 1},
    {"dxvk_spec_p7", "leaf-dxvk-spec.frag", false, false, {255, 64, 64}, 3, 8},
    {"dxvk_dyn_p0", "leaf-dxvk-dyn.frag", false, false, {64, 255, 64}, 0, 1},
    {"dxvk_dyn_p7", "leaf-dxvk-dyn.frag", false, false, {64, 255, 64}, 0, 8},
    {"dxvk_dyn_pF", "leaf-dxvk-dyn.frag", false, false, {64, 255, 64}, 0, 16},
    {"dxvk_spec_p0_gpl", "leaf-dxvk-spec.frag", false, true, {255, 64, 64}, 3, 1},
    {"dxvk_dyn_p0_gpl", "leaf-dxvk-dyn.frag", false, true, {64, 255, 64}, 0, 1},
};

/* GREATER_OR_EQUAL against 0.5 (packed: 128/255). */
static const struct { int32_t op; float ref; } SPEC_OP = {VK_COMPARE_OP_GREATER_OR_EQUAL, 0.5f};
static const VkSpecializationMapEntry SPEC_OP_MAP[] = {{0, 0, 4}, {1, 4, 4}};
static const VkSpecializationInfo SPEC_OP_INFO = {2, SPEC_OP_MAP, sizeof(SPEC_OP), &SPEC_OP};
static const uint32_t SPEC_PACKED = ((uint32_t)VK_COMPARE_OP_GREATER_OR_EQUAL << 8) | (128u << 16);
static const VkSpecializationMapEntry SPEC_PACKED_MAP[] = {{0, 0, 4}};
static const VkSpecializationInfo SPEC_PACKED_INFO = {1, SPEC_PACKED_MAP, 4, &SPEC_PACKED};

#define CELL 32u

/* DXVK d3d9 maps legacy formats to Vulkan formats plus a view swizzle. A leaf texture whose
 * alpha arrives through a wrong swizzle is opaque. Each case samples a 4x4 texture (nearest)
 * through the view and compares every texel with the CPU expectation. */
typedef struct {
    const char *name; VkFormat fmt; uint32_t bpp; VkComponentMapping map;
} SwzCase;

#define SW(r, g, b, a) {VK_COMPONENT_SWIZZLE_##r, VK_COMPONENT_SWIZZLE_##g, VK_COMPONENT_SWIZZLE_##b, VK_COMPONENT_SWIZZLE_##a}
static const SwzCase SWZ[] = {
    {"L8_rrr1", VK_FORMAT_R8_UNORM, 1, SW(R, R, R, ONE)},
    {"A8_000r", VK_FORMAT_R8_UNORM, 1, SW(ZERO, ZERO, ZERO, R)},
    {"A8L8_rrrg", VK_FORMAT_R8G8_UNORM, 2, SW(R, R, R, G)},
    {"A8R8G8B8_id", VK_FORMAT_B8G8R8A8_UNORM, 4, SW(IDENTITY, IDENTITY, IDENTITY, IDENTITY)},
    {"X8R8G8B8_rgb1", VK_FORMAT_B8G8R8A8_UNORM, 4, SW(R, G, B, ONE)},
    {"A8B8G8R8_id", VK_FORMAT_R8G8B8A8_UNORM, 4, SW(IDENTITY, IDENTITY, IDENTITY, IDENTITY)},
    {"A1R5G5B5_id", VK_FORMAT_A1R5G5B5_UNORM_PACK16, 2, SW(IDENTITY, IDENTITY, IDENTITY, IDENTITY)},
    {"X1R5G5B5_rgb1", VK_FORMAT_A1R5G5B5_UNORM_PACK16, 2, SW(R, G, B, ONE)},
    {"A4R4G4B4_id", VK_FORMAT_B4G4R4A4_UNORM_PACK16, 2, SW(IDENTITY, IDENTITY, IDENTITY, IDENTITY)},
    {"R8G8B8A8_abgr", VK_FORMAT_R8G8B8A8_UNORM, 4, SW(A, B, G, R)},
};

/* Raw texel -> RGBA in [0,255] for the formats above. */
static void decode_texel(VkFormat f, const uint8_t *p, float out[4])
{
    uint16_t v16 = (uint16_t)(p[0] | p[1] << 8);
    switch (f) {
    case VK_FORMAT_R8_UNORM: out[0] = p[0]; out[1] = 0; out[2] = 0; out[3] = 255; break;
    case VK_FORMAT_R8G8_UNORM: out[0] = p[0]; out[1] = p[1]; out[2] = 0; out[3] = 255; break;
    case VK_FORMAT_B8G8R8A8_UNORM: out[0] = p[2]; out[1] = p[1]; out[2] = p[0]; out[3] = p[3]; break;
    case VK_FORMAT_R8G8B8A8_UNORM: out[0] = p[0]; out[1] = p[1]; out[2] = p[2]; out[3] = p[3]; break;
    case VK_FORMAT_A1R5G5B5_UNORM_PACK16:
        out[0] = ((v16 >> 10) & 31) * 255.0f / 31; out[1] = ((v16 >> 5) & 31) * 255.0f / 31;
        out[2] = (v16 & 31) * 255.0f / 31; out[3] = (v16 >> 15) ? 255 : 0; break;
    case VK_FORMAT_B4G4R4A4_UNORM_PACK16:
        out[0] = ((v16 >> 4) & 15) * 17.0f; out[1] = ((v16 >> 8) & 15) * 17.0f;
        out[2] = ((v16 >> 12) & 15) * 17.0f; out[3] = (v16 & 15) * 17.0f; break;
    default: out[0] = out[1] = out[2] = out[3] = -1; break;
    }
}

static float swizzled(const float c[4], VkComponentSwizzle s, int idx)
{
    switch (s) {
    case VK_COMPONENT_SWIZZLE_IDENTITY: return c[idx];
    case VK_COMPONENT_SWIZZLE_ZERO: return 0;
    case VK_COMPONENT_SWIZZLE_ONE: return 255;
    default: return c[s - VK_COMPONENT_SWIZZLE_R];
    }
}

static unsigned swizzle_tests(void)
{
    const uint32_t n = ARRAY_LEN(SWZ), w = 4 * n, h = 4;
    VkSampler smp = smp_simple(VK_FILTER_NEAREST);
    Img tex[ARRAY_LEN(SWZ)];
    VkImageView views[ARRAY_LEN(SWZ)];
    uint8_t data[ARRAY_LEN(SWZ)][64];
    bool supported[ARRAY_LEN(SWZ)];
    for (uint32_t i = 0; i < n; i++) {
        VkFormatProperties fp;
        vkGetPhysicalDeviceFormatProperties(phys, SWZ[i].fmt, &fp);
        supported[i] = (fp.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) != 0;
        if (!supported[i]) continue;
        /* Bytes chosen so every alpha/1-bit value and every channel differs. */
        for (uint32_t k = 0; k < 16 * SWZ[i].bpp; k++) data[i][k] = (uint8_t)(k * 37u + 11u + i * 5u);
        if (SWZ[i].fmt == VK_FORMAT_A1R5G5B5_UNORM_PACK16) /* both 1-bit alpha states */
            for (uint32_t t = 0; t < 16; t++)
                data[i][2 * t + 1] = (uint8_t)((data[i][2 * t + 1] & 0x7f) | ((t & 1) << 7));
        tex[i] = img_new(SWZ[i].fmt, 4, 4, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
        img_upload(&tex[i], VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, data[i], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = tex[i].img,
            .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = SWZ[i].fmt, .components = SWZ[i].map,
            .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
        VKC(vkCreateImageView(dev, &vi, NULL, &views[i]));
    }
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, w, h);
    PipeDesc pd = pipe_defaults(t.rp, "fstri.vert", "tex.frag", 1);
    VkPipeline pipe = pipe_new(&pd);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
    for (uint32_t i = 0; i < n; i++) {
        if (!supported[i]) continue;
        rect(t.cb, (int32_t)(4 * i), 0, 4, 4);
        ds_bind(t.cb, ds_new(views[i], smp, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
        float pc[16] = {(float)(4 * i), 0.0f, 0.25f, 0.25f, 0.0f, 0.0f, 0.0f, 0.0f};
        push(t.cb, pc);
        vkCmdDraw(t.cb, 3, 1, 0, 0);
    }
    vkCmdEndRenderPass(t.cb);
    Buf rb = buf_new((VkDeviceSize)w * h * 4, 0);
    VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {w, h, 1}};
    vkCmdCopyImageToBuffer(t.cb, t.rt.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &copy);
    mem_barrier(t.cb);
    cb_submit(t.cb);

    unsigned failed = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (!supported[i]) {
            printf("SWIZZLECASE case=%s result=SKIP unsupported\n", SWZ[i].name);
            continue;
        }
        unsigned bad = 0;
        char first[96] = "";
        for (uint32_t y = 0; y < 4; y++)
            for (uint32_t x = 0; x < 4; x++) {
                float c[4], e[4];
                decode_texel(SWZ[i].fmt, data[i] + (y * 4 + x) * SWZ[i].bpp, c);
                e[0] = swizzled(c, SWZ[i].map.r, 0); e[1] = swizzled(c, SWZ[i].map.g, 1);
                e[2] = swizzled(c, SWZ[i].map.b, 2); e[3] = swizzled(c, SWZ[i].map.a, 3);
                const uint8_t *p = (const uint8_t *)rb.map + ((size_t)y * w + 4 * i + x) * 4;
                bool ok = true;
                for (int k = 0; k < 4; k++) ok &= fabsf(p[k] - e[k]) <= 1.01f;
                if (!ok && !bad)
                    snprintf(first, sizeof(first), " first=(%u,%u) got=(%u,%u,%u,%u) want=(%.0f,%.0f,%.0f,%.0f)",
                             x, y, p[0], p[1], p[2], p[3], e[0], e[1], e[2], e[3]);
                bad += !ok;
            }
        failed += bad != 0;
        printf("SWIZZLECASE case=%s result=%s bad=%u/16%s\n", SWZ[i].name, bad ? "FAIL" : "PASS", bad, first);
    }
    return failed;
}

/* Games always draw foliage with a depth buffer, and vkd3d-proton passes D3D12 AlphaToCoverage
 * to Vulkan even without MSAA. Each cell draws the checker leaf at depth 0.5 (test LESS, write),
 * then a red full-screen quad at depth 0.75: hole pixels must end up red (no colour and no depth
 * from the leaf), leaf pixels keep the leaf colour. 4x targets are resolved before the check. */
typedef struct { const char *name, *fs; bool a2c; uint8_t rgb[3]; } DCell;
static const DCell DCELLS[] = {
    {"a2c", "leaf-a2c.frag", true, {255, 255, 0}},
    {"a2c_kill", "leaf-kill.frag", true, {0, 255, 0}},
    {"demote", "leaf-demote.frag", false, {0, 0, 255}},
    {"kill", "leaf-kill.frag", false, {0, 255, 0}},
};

static int dcell_only = -1; /* >= 0: draw only that DCELLS entry (IB captures) */

static unsigned depth_tests(VkSampleCountFlagBits s, VkFormat df, const char *dname)
{
    VkImageFormatProperties ifp;
    PFN_vkGetPhysicalDeviceImageFormatProperties get_ifp =
        (PFN_vkGetPhysicalDeviceImageFormatProperties)gipa(inst, "vkGetPhysicalDeviceImageFormatProperties");
    if (!get_ifp || get_ifp(phys, df, VK_IMAGE_TYPE_2D, VK_IMAGE_TILING_OPTIMAL, U_DS, 0, &ifp) ||
        !(ifp.sampleCounts & s)) {
        printf("DEPTHCASE depth=%s samples=%d result=SKIP unsupported\n", dname, (int)s);
        return 0;
    }
    const uint32_t n = ARRAY_LEN(DCELLS), w = CELL * n, h = CELL;
    const VkFormat cf = VK_FORMAT_R8G8B8A8_UNORM;
    Img c = img_new(cf, w, h, 1, 1, s, U_RT);
    Img z = img_new(df, w, h, 1, 1, s, U_DS);
    Img r = s > 1 ? img_new(cf, w, h, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT) : c;
    RpDesc rd = {.ncolor = 1, .color = {cf}, .depth = df, .samples = s, .resolve = s > 1};
    VkRenderPass rp = rp_new(&rd);
    VkImageView views[3] = {c.view, z.view, r.view};
    VkFramebuffer fb = fb_new(rp, s > 1 ? 3 : 2, views, w, h);
    VkClearValue cv[2] = {{.color = {{0, 0, 0, 1}}}, {.depthStencil = {1.0f, 0}}};
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp, fb, w, h, 2, cv);
    for (uint32_t i = 0; i < n; i++) {
        if (dcell_only >= 0 && (int)i != dcell_only) continue;
        PipeDesc pd = pipe_defaults(rp, "fstri.vert", DCELLS[i].fs, 1);
        pd.samples = s;
        pd.a2c = DCELLS[i].a2c;
        pd.depth_test = pd.depth_write = true;
        rect(cb, (int32_t)(i * CELL), 0, CELL, CELL);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
        push_color(cb, DCELLS[i].rgb[0] / 255.0f, DCELLS[i].rgb[1] / 255.0f, DCELLS[i].rgb[2] / 255.0f, 1.0f, 0.5f);
        vkCmdDraw(cb, 3, 1, 0, 0);
    }
    PipeDesc pb = pipe_defaults(rp, "fstri.vert", "pcol.frag", 1);
    pb.samples = s;
    pb.depth_test = pb.depth_write = true;
    rect(cb, 0, 0, w, h);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pb));
    push_color(cb, 1.0f, 0.0f, 0.0f, 1.0f, 0.75f);
    vkCmdDraw(cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(cb);
    Buf rb = buf_new((VkDeviceSize)w * h * 4, 0);
    VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {w, h, 1}};
    vkCmdCopyImageToBuffer(cb, r.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &copy);
    /* D32 1x: also read the depth the hole and leaf pixels ended with (hole must stay 0.75 after the
     * red quad, i.e. the leaf wrote nothing there; leaf pixels keep 0.5). */
    Buf zb = {0};
    const bool read_z = s == VK_SAMPLE_COUNT_1_BIT && df == VK_FORMAT_D32_SFLOAT;
    if (read_z) {
        zb = buf_new((VkDeviceSize)w * h * 4, 0);
        VkBufferImageCopy zc = {.imageSubresource = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 0, 1}, .imageExtent = {w, h, 1}};
        vkCmdCopyImageToBuffer(cb, z.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, zb.buf, 1, &zc);
    }
    mem_barrier(cb);
    cb_submit(cb);

    unsigned failed = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (dcell_only >= 0 && (int)i != dcell_only) continue;
        if (read_z) {
            const float *zf = (const float *)zb.map;
            printf("DEPTHVALUE case=%s hole_z=%.3f leaf_z=%.3f\n", DCELLS[i].name, zf[i * CELL], zf[i * CELL + 4]);
        }
        unsigned leaf_bad = 0, hole_bad = 0;
        char first[96] = "";
        for (uint32_t y = 0; y < h; y++)
            for (uint32_t x = i * CELL; x < (i + 1) * CELL; x++) {
                const uint8_t *p = (const uint8_t *)rb.map + ((size_t)y * w + x) * 4;
                const bool is_leaf = ((x >> 2) ^ (y >> 2)) & 1u;
                const uint8_t *want = is_leaf ? DCELLS[i].rgb : (const uint8_t[]){255, 0, 0};
                const bool ok = abs(p[0] - want[0]) <= 1 && abs(p[1] - want[1]) <= 1 && abs(p[2] - want[2]) <= 1;
                if (!ok && !leaf_bad && !hole_bad)
                    snprintf(first, sizeof(first), " first=(%u,%u,%s) rgba=(%u,%u,%u,%u)", x - i * CELL, y,
                             is_leaf ? "leaf" : "hole", p[0], p[1], p[2], p[3]);
                if (!ok) { if (is_leaf) leaf_bad++; else hole_bad++; }
            }
        const bool pass = !leaf_bad && !hole_bad;
        failed += !pass;
        printf("DEPTHCASE depth=%s samples=%d case=%s result=%s leaf_bad=%u/512 hole_bad=%u/512%s\n", dname, (int)s,
               DCELLS[i].name, pass ? "PASS" : "FAIL", leaf_bad, hole_bad, first);
    }
    return failed;
}

/* Z-prepass foliage (Dunia and many DX9 engines): pass 1 draws the leaf with the alpha test and
 * colour writes off (depth only), pass 2 draws it again with colour, depth EQUAL and no alpha test,
 * then a red quad at 0.75. Holes must end up red: the prepass must not leave depth there.
 * nocolor: colour write mask 0 (the PS has no colour output); the shader variants kill or demote. */
static unsigned prepass_tests(const char *fs, const char *name)
{
    const uint32_t w = CELL, h = CELL;
    const VkFormat cf = VK_FORMAT_R8G8B8A8_UNORM, df = VK_FORMAT_D32_SFLOAT;
    Img c = img_new(cf, w, h, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    Img z = img_new(df, w, h, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_DS);
    RpDesc rd = {.ncolor = 1, .color = {cf}, .depth = df};
    VkRenderPass rp = rp_new(&rd);
    VkImageView views[2] = {c.view, z.view};
    VkFramebuffer fb = fb_new(rp, 2, views, w, h);
    VkClearValue cv[2] = {{.color = {{0, 0, 0, 1}}}, {.depthStencil = {1.0f, 0}}};
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp, fb, w, h, 2, cv);
    rect(cb, 0, 0, w, h);
    PipeDesc p1 = pipe_defaults(rp, "fstri.vert", fs, 1);
    p1.depth_test = p1.depth_write = true;
    p1.blend[0].colorWriteMask = 0;
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&p1));
    push_color(cb, 0.0f, 1.0f, 0.0f, 1.0f, 0.5f);
    vkCmdDraw(cb, 3, 1, 0, 0);
    PipeDesc p2 = pipe_defaults(rp, "fstri.vert", "pcol.frag", 1);
    p2.depth_test = true;
    p2.depth_op = VK_COMPARE_OP_EQUAL;
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&p2));
    push_color(cb, 0.0f, 1.0f, 0.0f, 1.0f, 0.5f);
    vkCmdDraw(cb, 3, 1, 0, 0);
    PipeDesc p3 = pipe_defaults(rp, "fstri.vert", "pcol.frag", 1);
    p3.depth_test = p3.depth_write = true;
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&p3));
    push_color(cb, 1.0f, 0.0f, 0.0f, 1.0f, 0.75f);
    vkCmdDraw(cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(cb);
    Buf rb = buf_new((VkDeviceSize)w * h * 4, 0);
    VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {w, h, 1}};
    vkCmdCopyImageToBuffer(cb, c.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &copy);
    mem_barrier(cb);
    cb_submit(cb);
    unsigned leaf_bad = 0, hole_bad = 0;
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++) {
            const uint8_t *p = (const uint8_t *)rb.map + ((size_t)y * w + x) * 4;
            const bool is_leaf = ((x >> 2) ^ (y >> 2)) & 1u;
            const bool ok = is_leaf ? (p[0] <= 1 && p[1] >= 254 && p[2] <= 1) : (p[0] >= 254 && p[1] <= 1 && p[2] <= 1);
            if (!ok) { if (is_leaf) leaf_bad++; else hole_bad++; }
        }
    printf("PREPASSCASE case=%s result=%s leaf_bad=%u/512 hole_bad=%u/512\n", name,
           leaf_bad || hole_bad ? "FAIL" : "PASS", leaf_bad, hole_bad);
    return leaf_bad || hole_bad;
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s <icd.so|system> <spv_dir> [nogpl]\n", argv[0]);
        return 2;
    }
    /* "killonly": only the D32 1x depth case with the discard cell, small enough for IB captures. */
    const bool kill_only = argc > 3 && !strcmp(argv[3], "killonly");
    const bool gpl = !(argc > 3 && (!strcmp(argv[3], "nogpl") || kill_only));
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    probe_api_version = VK_API_VERSION_1_3;

    static VkPhysicalDeviceShaderDemoteToHelperInvocationFeatures demote = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_DEMOTE_TO_HELPER_INVOCATION_FEATURES,
        .shaderDemoteToHelperInvocation = VK_TRUE};
    static VkPhysicalDeviceGraphicsPipelineLibraryFeaturesEXT library = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GRAPHICS_PIPELINE_LIBRARY_FEATURES_EXT,
        .pNext = &demote, .graphicsPipelineLibrary = VK_TRUE};
    static const char *const library_extensions[] = {VK_KHR_PIPELINE_LIBRARY_EXTENSION_NAME,
                                                     VK_EXT_GRAPHICS_PIPELINE_LIBRARY_EXTENSION_NAME};
    if (gpl) {
        probe_device_extensions = library_extensions;
        probe_device_extension_count = ARRAY_LEN(library_extensions);
        probe_device_features = &library;
    } else {
        probe_device_features = &demote;
    }
    init_vulkan(argv[1]);
    printf("FOLIAGE device=\"%s\" driverVersion=0x%x gpl=%d\n", props.deviceName, props.driverVersion, gpl);
    if (kill_only) {
        dcell_only = 3; /* "kill" */
        const unsigned f = depth_tests(VK_SAMPLE_COUNT_1_BIT, VK_FORMAT_D32_SFLOAT, "D32");
        printf("foliage_probe=%s killonly\n", f ? "FAIL" : "PASS");
        return f ? 1 : 0;
    }

    const uint32_t ncells = ARRAY_LEN(CELLS), w = CELL * ncells, h = CELL;
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, w, h);
    for (uint32_t i = 0; i < ncells; i++) {
        const Cell *c = &CELLS[i];
        if (c->lib && !gpl) continue;
        PipeDesc pd = pipe_defaults(t.rp, "fstri.vert", c->fs, 1);
        pd.a2c = c->a2c;
        pd.vertex_library = c->lib;
        rect(t.cb, (int32_t)(i * CELL), 0, CELL, CELL);
        const uint32_t prec = c->ramp ? (uint32_t)c->ramp - 1 : 0;
        const uint32_t dxvk_spec[2] = {VK_COMPARE_OP_GREATER_OR_EQUAL, prec};
        static const VkSpecializationMapEntry DXVK_MAP[] = {{0, 0, 4}, {1, 4, 4}};
        const VkSpecializationInfo dxvk_info = {2, DXVK_MAP, sizeof(dxvk_spec), dxvk_spec};
        probe_fs_spec = c->spec == 1 ? &SPEC_OP_INFO : c->spec == 2 ? &SPEC_PACKED_INFO
                      : c->spec == 3 ? &dxvk_info : NULL;
        vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
        probe_fs_spec = NULL;
        /* a = colour, b = (compare op GREATER_OR_EQUAL, reference 0.5), d.x = depth.
         * Ramp cells: b = DXVK (op, precision, alpha ref 128) as raw uint bits. */
        float pc[16] = {c->rgb[0] / 255.0f, c->rgb[1] / 255.0f, c->rgb[2] / 255.0f, 1.0f,
                        (float)VK_COMPARE_OP_GREATER_OR_EQUAL, 0.5f};
        if (c->ramp) {
            const uint32_t bits[3] = {VK_COMPARE_OP_GREATER_OR_EQUAL, prec, 128};
            memcpy(&pc[4], bits, sizeof(bits));
        }
        push(t.cb, pc);
        vkCmdDraw(t.cb, 3, 1, 0, 0);
    }
    vkCmdEndRenderPass(t.cb);
    Buf rb = buf_new((VkDeviceSize)w * h * 4, 0);
    VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                              .imageExtent = {w, h, 1}};
    vkCmdCopyImageToBuffer(t.cb, t.rt.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &copy);
    mem_barrier(t.cb);
    cb_submit(t.cb);

    unsigned failed = 0, run = 0;
    for (uint32_t i = 0; i < ncells; i++) {
        const Cell *c = &CELLS[i];
        if (c->lib && !gpl) {
            printf("FOLIAGECASE case=%s result=SKIP\n", c->name);
            continue;
        }
        unsigned leaf_bad = 0, hole_bad = 0, leaf = 0, hole = 0;
        int first_x = -1, first_y = -1;
        uint8_t first[4] = {0};
        for (uint32_t y = 0; y < h; y++)
            for (uint32_t x = i * CELL; x < (i + 1) * CELL; x++) {
                const uint8_t *p = (const uint8_t *)rb.map + ((size_t)y * w + x) * 4;
                /* Ramp: alpha (8*lx+3)/255 passes GEQUAL 128 from local column 16 on. */
                const bool is_leaf = c->ramp ? (x - i * CELL) >= 16 : (((x >> 2) ^ (y >> 2)) & 1u);
                bool ok;
                if (is_leaf) {
                    leaf++;
                    ok = abs(p[0] - c->rgb[0]) <= 1 && abs(p[1] - c->rgb[1]) <= 1 && abs(p[2] - c->rgb[2]) <= 1;
                    leaf_bad += !ok;
                } else {
                    hole++;
                    ok = p[0] == 0 && p[1] == 0 && p[2] == 0;
                    hole_bad += !ok;
                }
                if (!ok && first_x < 0) {
                    first_x = (int)(x - i * CELL); first_y = (int)y;
                    memcpy(first, p, 4);
                }
            }
        const bool pass = !leaf_bad && !hole_bad;
        run++;
        failed += !pass;
        printf("FOLIAGECASE case=%s result=%s leaf_bad=%u/%u hole_bad=%u/%u", c->name, pass ? "PASS" : "FAIL",
               leaf_bad, leaf, hole_bad, hole);
        if (!pass)
            printf(" first=(%d,%d) rgba=(%u,%u,%u,%u)", first_x, first_y, first[0], first[1], first[2], first[3]);
        printf("\n");
    }
    const unsigned swz_failed = swizzle_tests();
    unsigned depth_failed = 0;
    const struct { VkFormat f; const char *n; } dfs[] = {
        {VK_FORMAT_D32_SFLOAT, "D32"}, {VK_FORMAT_D24_UNORM_S8_UINT, "D24S8"},
        {VK_FORMAT_D32_SFLOAT_S8_UINT, "D32S8"}, {VK_FORMAT_D16_UNORM, "D16"}};
    for (unsigned d = 0; d < ARRAY_LEN(dfs); d++) {
        depth_failed += depth_tests(VK_SAMPLE_COUNT_1_BIT, dfs[d].f, dfs[d].n);
        depth_failed += depth_tests(VK_SAMPLE_COUNT_4_BIT, dfs[d].f, dfs[d].n);
    }
    depth_failed += prepass_tests("leaf-kill.frag", "prepass_kill_nocolor");
    depth_failed += prepass_tests("leaf-demote.frag", "prepass_demote_nocolor");
    printf("foliage_probe=%s cases=%u failed=%u swizzle_failed=%u depth_failed=%u\n",
           failed || swz_failed || depth_failed ? "FAIL" : "PASS", run, failed, swz_failed, depth_failed);
    return failed || swz_failed || depth_failed ? 1 : 0;
}
