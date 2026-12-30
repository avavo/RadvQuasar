#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wsign-compare"
#include "util/format/texcompress_bptc_tmp.h"
#pragma clang diagnostic pop
#include <time.h>

static uint32_t rng_state;
static PFN_vkCmdCopyBufferToImage2 copy_buffer_to_image2;
static const char *upload_api = "legacy";
#include "vk-async-upload.inc"

static uint32_t pattern_rand(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

static VkFormat pattern_base(VkFormat f) {
    switch (f) {
    case VK_FORMAT_BC1_RGB_UNORM_BLOCK: case VK_FORMAT_BC1_RGB_SRGB_BLOCK: return VK_FORMAT_BC1_RGBA_UNORM_BLOCK;
    case VK_FORMAT_BC1_RGBA_SRGB_BLOCK: return VK_FORMAT_BC1_RGBA_UNORM_BLOCK;
    case VK_FORMAT_BC2_SRGB_BLOCK: return VK_FORMAT_BC2_UNORM_BLOCK;
    case VK_FORMAT_BC3_SRGB_BLOCK: return VK_FORMAT_BC3_UNORM_BLOCK;
    case VK_FORMAT_BC4_SNORM_BLOCK: return VK_FORMAT_BC4_UNORM_BLOCK;
    case VK_FORMAT_BC5_SNORM_BLOCK: return VK_FORMAT_BC5_UNORM_BLOCK;
    case VK_FORMAT_BC7_SRGB_BLOCK: return VK_FORMAT_BC7_UNORM_BLOCK;
    default: return f;
    }
}
static bool pattern_srgb(VkFormat f) { return f == VK_FORMAT_BC1_RGB_SRGB_BLOCK || f == VK_FORMAT_BC1_RGBA_SRGB_BLOCK || f == VK_FORMAT_BC2_SRGB_BLOCK ||
    f == VK_FORMAT_BC3_SRGB_BLOCK || f == VK_FORMAT_BC7_SRGB_BLOCK; }
static bool pattern_signed(VkFormat f) { return f == VK_FORMAT_BC4_SNORM_BLOCK || f == VK_FORMAT_BC5_SNORM_BLOCK; }
static unsigned block_size(VkFormat format)
{
    format = pattern_base(format);
    return format == VK_FORMAT_BC1_RGBA_UNORM_BLOCK || format == VK_FORMAT_BC4_UNORM_BLOCK ? 8 : 16;
}

static void make_block(uint8_t *block, VkFormat format, unsigned index)
{
    format = pattern_base(format);
    unsigned bytes = block_size(format);
    for (unsigned i = 0; i < bytes; i++) block[i] = pattern_rand() & 255;
    if (format == VK_FORMAT_BC7_UNORM_BLOCK) {
        unsigned mode = index & 7;
        block[0] = (block[0] & ~((1u << (mode + 1)) - 1)) | (1u << mode);
    }
    if (format == VK_FORMAT_BC3_UNORM_BLOCK || format == VK_FORMAT_BC4_UNORM_BLOCK ||
        format == VK_FORMAT_BC5_UNORM_BLOCK) {
        unsigned channels = format == VK_FORMAT_BC5_UNORM_BLOCK ? 2 : 1;
        for (unsigned ch = 0; ch < channels; ch++) {
            uint8_t *alpha = block + ch * 8;
            alpha[0] = (index & 1) ? 17 : 237;
            alpha[1] = (index & 1) ? 237 : 17;
        }
    }
}

static void decode_565(uint16_t c, uint8_t *out)
{
    unsigned r = c >> 11, g = (c >> 5) & 63, b = c & 31;
    out[0] = (r << 3) | (r >> 2);
    out[1] = (g << 2) | (g >> 4);
    out[2] = (b << 3) | (b >> 2);
    out[3] = 255;
}

static void decode_color(const uint8_t *src, bool force_four, uint8_t *out)
{
    uint16_t c0, c1;
    uint32_t selectors;
    memcpy(&c0, src, 2);
    memcpy(&c1, src + 2, 2);
    memcpy(&selectors, src + 4, 4);
    uint8_t palette[4][4] = {{0}};
    decode_565(c0, palette[0]);
    decode_565(c1, palette[1]);
    if (c0 > c1 || force_four) {
        for (unsigned ch = 0; ch < 3; ch++) {
            palette[2][ch] = (2 * palette[0][ch] + palette[1][ch]) / 3;
            palette[3][ch] = (palette[0][ch] + 2 * palette[1][ch]) / 3;
        }
        palette[2][3] = palette[3][3] = 255;
    } else {
        for (unsigned ch = 0; ch < 3; ch++)
            palette[2][ch] = (palette[0][ch] + palette[1][ch]) / 2;
        palette[2][3] = 255;
    }
    for (unsigned p = 0; p < 16; p++) memcpy(out + 4 * p, palette[(selectors >> (2 * p)) & 3], 4);
}

static void decode_alpha(const uint8_t *src, uint8_t *out, unsigned channel)
{
    unsigned palette[8] = {src[0], src[1]};
    if (src[0] > src[1]) {
        for (unsigned i = 2; i < 8; i++) palette[i] = ((8 - i) * src[0] + (i - 1) * src[1]) / 7;
    } else {
        for (unsigned i = 2; i < 6; i++) palette[i] = ((6 - i) * src[0] + (i - 1) * src[1]) / 5;
        palette[6] = 0;
        palette[7] = 255;
    }
    uint64_t selectors = 0;
    for (unsigned i = 0; i < 6; i++) selectors |= (uint64_t)src[i + 2] << (i * 8);
    for (unsigned p = 0; p < 16; p++) out[4 * p + channel] = palette[(selectors >> (3 * p)) & 7];
}

static void decode_signed_float(const uint8_t *block, VkFormat format, float out[64])
{
    for (unsigned p = 0; p < 16; p++) {
        out[p * 4] = out[p * 4 + 1] = out[p * 4 + 2] = 0;
        out[p * 4 + 3] = 1;
    }
    for (unsigned ch = 0; ch < (format == VK_FORMAT_BC5_SNORM_BLOCK ? 2u : 1u); ch++) {
        const uint8_t *src = block + ch * 8;
        float a = fmaxf(-1, (int8_t)src[0] / 127.0f), b = fmaxf(-1, (int8_t)src[1] / 127.0f);
        float palette[8] = {a, b};
        if (a > b) for (unsigned i = 2; i < 8; i++) palette[i] = ((8-i)*a + (i-1)*b) / 7;
        else {
            for (unsigned i = 2; i < 6; i++) palette[i] = ((6-i)*a + (i-1)*b) / 5;
            palette[6] = -1; palette[7] = 1;
        }
        uint64_t bits = 0;
        for (unsigned i = 0; i < 6; i++) bits |= (uint64_t)src[2+i] << (8*i);
        for (unsigned p = 0; p < 16; p++) out[p*4+ch] = roundf(palette[(bits >> (3*p)) & 7] * 127) / 127;
    }
}

static void decode_block(const uint8_t *block, VkFormat format, uint8_t *out)
{
    VkFormat original = format;
    format = pattern_base(format);
    if (original == VK_FORMAT_BC6H_UFLOAT_BLOCK || original == VK_FORMAT_BC6H_SFLOAT_BLOCK) {
        float decoded[64];
        decompress_rgb_float(4, 4, block, 16, decoded, 64, original == VK_FORMAT_BC6H_SFLOAT_BLOCK);
        for (unsigned p=0; p<16; p++)
            for (unsigned ch=0; ch<4; ch++) {
                float value = ch == 3 ? 1 : decoded[p*4+ch];
                out[p*4+ch] = (uint8_t)lroundf(fminf(1, fmaxf(0, value))*255);
            }
        return;
    }
    if (pattern_signed(original)) {
        for (unsigned p=0; p<16; p++) {
            out[p*4] = out[p*4+1] = out[p*4+2] = 0; out[p*4+3] = 255;
        }
        for (unsigned ch=0; ch<(original == VK_FORMAT_BC5_SNORM_BLOCK ? 2u : 1u); ch++) {
            const uint8_t *src=block+ch*8;
            float e0=fmaxf(-1, (int8_t)src[0]/127.0f), e1=fmaxf(-1,(int8_t)src[1]/127.0f);
            float palette[8]={e0,e1};
            if (e0>e1) for (unsigned i=2;i<8;i++) palette[i]=((8-i)*e0+(i-1)*e1)/7;
            else {
                for (unsigned i=2;i<6;i++) palette[i]=((6-i)*e0+(i-1)*e1)/5;
                palette[6]=-1; palette[7]=1;
            }
            uint64_t bits=0; for(unsigned i=0;i<6;i++) bits|=(uint64_t)src[2+i]<<(8*i);
            for (unsigned p=0;p<16;p++) {
                float value=roundf(palette[(bits>>(3*p))&7]*127)/127;
                out[p*4+ch]=(uint8_t)lroundf(fmaxf(0,value)*255);
            }
        }
        return;
    }
    if (format == VK_FORMAT_BC7_UNORM_BLOCK) {
        decompress_rgba_unorm(4, 4, block, 16, out, 16);
    } else if (format == VK_FORMAT_BC4_UNORM_BLOCK || format == VK_FORMAT_BC5_UNORM_BLOCK) {
        for (unsigned p = 0; p < 16; p++) {
            out[4 * p] = out[4 * p + 1] = out[4 * p + 2] = 0;
            out[4 * p + 3] = 255;
        }
        decode_alpha(block, out, 0);
        if (format == VK_FORMAT_BC5_UNORM_BLOCK) decode_alpha(block + 8, out, 1);
    } else {
        bool bc1 = format == VK_FORMAT_BC1_RGBA_UNORM_BLOCK;
        decode_color(block + (bc1 ? 0 : 8), !bc1, out);
        if (format == VK_FORMAT_BC2_UNORM_BLOCK) {
            for (unsigned p = 0; p < 16; p++) out[4 * p + 3] = ((block[p / 2] >> ((p & 1) * 4)) & 15) * 17;
        } else if (format == VK_FORMAT_BC3_UNORM_BLOCK) {
            decode_alpha(block, out, 3);
        }
    }
    if (original == VK_FORMAT_BC1_RGB_UNORM_BLOCK || original == VK_FORMAT_BC1_RGB_SRGB_BLOCK)
        for (unsigned p=0; p<16; p++) out[p*4+3]=255;
    if (pattern_srgb(original))
        for (unsigned p=0; p<16; p++) for(unsigned ch=0; ch<3; ch++) {
            float value=out[p*4+ch]/255.0f;
            value=value<=0.04045f ? value/12.92f : powf((value+0.055f)/1.055f,2.4f);
            out[p*4+ch]=(uint8_t)lroundf(value*255);
        }
}

static void pattern_case(VkFormat format, const char *name, const char *variant)
{
    const char *material_variants[] = {"gather-r", "gather-g", "gather-b", "gather-a",
        "gather-swizzle", "alpha-test", "alpha-blend", "alpha-derivative", "sample-grad", "sample-bias"};
    unsigned material = 0;
    for (unsigned i = 0; i < ARRAY_LEN(material_variants); i++)
        if (!strcmp(variant, material_variants[i])) material = i + 1;
    bool filtered_mip = !strcmp(variant, "mipfilter");
    bool batch_mips = !strcmp(variant, "mipbatch");
    bool multi_region = !strcmp(variant, "multiregion");
    bool mipmap = !strcmp(variant, "mip") || filtered_mip || batch_mips;
    bool linear = !strcmp(variant, "linear") || filtered_mip;
    bool anisotropic = !strcmp(variant, "aniso");
    bool bc6_view = !strcmp(variant, "floatview");
    bool alias = !strcmp(variant, "viewalias") || bc6_view;
    if (bc6_view && format != VK_FORMAT_BC6H_UFLOAT_BLOCK && format != VK_FORMAT_BC6H_SFLOAT_BLOCK) exit(2);
    bool uncompressed_control = getenv("BCN_UNCOMPRESSED_CONTROL") != NULL;
    if (uncompressed_control && ((!anisotropic && !material) ||
        (anisotropic && format != VK_FORMAT_BC1_RGBA_UNORM_BLOCK) || pattern_signed(format) ||
        format == VK_FORMAT_BC6H_UFLOAT_BLOCK || format == VK_FORMAT_BC6H_SFLOAT_BLOCK)) exit(2);
    const char *input_pixels = getenv("BCN_INPUT_PIXELS");
    if (input_pixels && (!uncompressed_control || !material)) exit(2);
    VkFormat sample_format = bc6_view ? (format == VK_FORMAT_BC6H_UFLOAT_BLOCK ?
        VK_FORMAT_BC6H_SFLOAT_BLOCK : VK_FORMAT_BC6H_UFLOAT_BLOCK) :
        alias ? (VkFormat)(format + (pattern_srgb(format) ? -1 : 1)) : format;
    bool imagecopy = !strcmp(variant, "imagecopy");
    bool blockcopy = !strcmp(variant, "blockcopy");
    bool subblocks = !strcmp(variant, "subblocks");
    const bool paired_bc6h = getenv("BCN_PAIRED_BC6H") != NULL;
    if (paired_bc6h && (!getenv("TMPDIR") ||
        (format != VK_FORMAT_BC6H_UFLOAT_BLOCK && format != VK_FORMAT_BC6H_SFLOAT_BLOCK))) exit(2);
    bool floating = !strcmp(variant, "float") || bc6_view || paired_bc6h;
    bool reduction = !strcmp(variant, "min") || !strcmp(variant, "max");
    bool reduce_max = !strcmp(variant, "max");
    floating |= reduction && (pattern_signed(format) || format == VK_FORMAT_BC6H_UFLOAT_BLOCK ||
                              format == VK_FORMAT_BC6H_SFLOAT_BLOCK);
    bool arraycase = !strcmp(variant, "array");
    bool volumecase = !strcmp(variant, "volume");
    const bool border_white = !strcmp(variant, "border-white") || !strcmp(variant, "border-swizzle");
    const bool border_black = !strcmp(variant, "border-black");
    const bool border = border_white || border_black;
    bool swizzle = !strcmp(variant, "swizzle") || material == 5 || !strcmp(variant, "border-swizzle");
    bool cuphead_size = !strcmp(variant, "cuphead");
    const bool dump_tiled = getenv("BCN_DUMP_TILED") != NULL;
    if (dump_tiled && (!cuphead_size || format != VK_FORMAT_BC3_UNORM_BLOCK)) exit(2);
    unsigned slices = arraycase || volumecase ? 3 : 1;
    if (floating && format != VK_FORMAT_BC6H_UFLOAT_BLOCK && format != VK_FORMAT_BC6H_SFLOAT_BLOCK && !pattern_signed(format)) exit(2);
    bool padded = strcmp(variant, "tight") != 0 && !cuphead_size;
    uint32_t base_w = cuphead_size ? 1024 : !strcmp(variant, "tiny") ? 1 : (!strcmp(variant, "tight") || blockcopy || multi_region || reduction) ? 128 : mipmap ? 512 : 257;
    uint32_t base_h = cuphead_size ? 512 : !strcmp(variant, "tiny") ? 1 : (!strcmp(variant, "tight") || blockcopy || multi_region || reduction) ? 128 : mipmap ? 256 : 129;
    if (subblocks) { base_w = 20; base_h = 12; }
    const char *asset_size = getenv("BCN_ASSET_SIZE");
    if (asset_size) {
        unsigned aw, ah; char tail;
        bool asset_variant = !strcmp(variant, "tight") || !strcmp(variant, "array") ||
            !strcmp(variant, "float") || !strcmp(variant, "padded") || !strcmp(variant, "mip") ||
            !strcmp(variant, "mipbatch") || !strcmp(variant, "volume") || !strcmp(variant, "imagecopy") ||
            !strcmp(variant, "blockcopy") || !strcmp(variant, "unaligned") || !strcmp(variant, "swizzle") ||
            !strcmp(variant, "viewalias");
        if (!asset_variant ||
            sscanf(asset_size, "%ux%u%c", &aw, &ah, &tail) != 2 ||
            !aw || !ah || aw > 4096 || ah > 4096 || !getenv("BCN_INPUT_BLOCKS")) exit(2);
        base_w = aw; base_h = ah;
    }
    unsigned levels = mipmap ? 4 : 1, selected = levels - 1;
    unsigned selected_slice = slices - 1;
    const char *asset_levels = getenv("BCN_ASSET_LEVELS");
    const char *asset_layers = getenv("BCN_ASSET_LAYERS");
    const char *asset_mip = getenv("BCN_ASSET_MIP");
    const char *asset_slice = getenv("BCN_ASSET_SLICE");
    const char *numbers[] = {asset_levels, asset_layers, asset_mip, asset_slice};
    unsigned *destinations[] = {&levels, &slices, &selected, &selected_slice};
    for (unsigned i = 0; i < ARRAY_LEN(numbers); i++) {
        if (!numbers[i]) continue;
        char *end;
        unsigned long value = strtoul(numbers[i], &end, 10);
        if (!asset_size || !numbers[i][0] || *end || value > 256) exit(2);
        *destinations[i] = (unsigned)value;
    }
    if (!levels || levels > 12 || !slices || (!arraycase && !volumecase && slices != 1) ||
        selected >= levels || selected_slice >= slices ||
        (volumecase && levels != 1) ||
        (base_w >> (levels - 1)) == 0 || (base_h >> (levels - 1)) == 0) exit(2);
    uint32_t w = base_w >> selected, h = base_h >> selected;
    size_t pixel_bytes = (size_t)w * h * (floating ? 16 : 4);
    uint8_t *expected = malloc(pixel_bytes);
    if (!expected) exit(1);
    uint8_t *input_blocks = NULL;
    const char *input_path = getenv("BCN_INPUT_BLOCKS");
    if (input_path) {
        if ((!cuphead_size || format != VK_FORMAT_BC3_UNORM_BLOCK) && !asset_size) exit(2);
        size_t input_size = 0;
        for (unsigned level = 0; level < levels; level++)
            input_size += (size_t)(((base_w >> level) + 3) / 4) *
                (((base_h >> level) + 3) / 4) * block_size(format) * slices;
        FILE *file = fopen(input_path, "rb");
        input_blocks = malloc(input_size);
        if (!file || !input_blocks) exit(1);
        size_t bytes = fread(input_blocks, 1, input_size, file);
        int extra = fgetc(file), error = ferror(file), closed = fclose(file);
        if (bytes != input_size || extra != EOF || error || closed) exit(1);
        printf("bcn_input=CAPTURED bytes=%zu path=%s\n", input_size, input_path);
    }
    Img padding_images[8] = {0};
    unsigned padding_count = 0;
    const char *padding_text = getenv("BCN_IMAGE_PADDING");
    if (padding_text) {
        char *end;
        unsigned long count = strtoul(padding_text, &end, 10);
        if (!cuphead_size || !padding_text[0] || *end || count > 7) exit(2);
        padding_count = (unsigned)count;
    }
    for (unsigned i = 0; i < padding_count; i++)
        padding_images[i] = img_new(format, base_w, base_h, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
    const char *mutable_text = getenv("BCN_IMAGE_MUTABLE");
    if (mutable_text) {
        if (!cuphead_size || strcmp(mutable_text, "1")) exit(2);
        probe_image_create_flags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT;
    }
    VkImageUsageFlags extra_usage = 0;
    const char *extra_text = getenv("BCN_IMAGE_TRANSFER_SRC");
    if (extra_text) {
        if (strcmp(extra_text, "1")) exit(2);
        extra_usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    }
    unsigned batch_count = 1;
    const char *batch_text = getenv("BCN_UPLOAD_BATCH");
    if (batch_text) {
        char *end;
        unsigned long count = strtoul(batch_text, &end, 10);
        if (!cuphead_size || format != VK_FORMAT_BC3_UNORM_BLOCK || !batch_text[0] || *end || count < 1 || count > 4) exit(2);
        batch_count = (unsigned)count;
    }
    Img batch_images[3] = {0};
    if (cuphead_size) printf("bcn_image_state padding=%u mutable=%u transfer_src=%u\n",
                            padding_count, mutable_text != NULL, extra_text != NULL);
    if (dump_tiled) probe_image_memory_required = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    if (alias) probe_image_create_flags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT;
    Img texture = img_new_ex(uncompressed_control ? VK_FORMAT_R8G8B8A8_UNORM : format, base_w, base_h, volumecase ? slices : 1,
        levels, arraycase ? slices : 1, VK_SAMPLE_COUNT_1_BIT,
        U_TEX | extra_usage | ((imagecopy || blockcopy) ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0), volumecase ? IMG_3D : IMG_2D);
    if (getenv("BCN_REPORT_ALLOCATION")) {
        VkMemoryRequirements requirement;
        vkGetImageMemoryRequirements(dev, texture.img, &requirement);
        printf("bcn_allocation bytes=%llu alignment=%llu width=%u height=%u levels=%u slices=%u\n",
               (unsigned long long)requirement.size, (unsigned long long)requirement.alignment,
               base_w, base_h, levels, slices);
    }
    for (unsigned i = 1; i < batch_count; i++)
        batch_images[i - 1] = img_new(format, base_w, base_h, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX | extra_usage);
    probe_image_create_flags = 0;
    probe_image_memory_required = 0;
    VkCommandBuffer mip_batch_cb = batch_mips ? probe_upload_begin() : VK_NULL_HANDLE;
    Buf retained_uploads[12] = {0};
    size_t input_level_offset = 0;
    for (unsigned level = 0; level < levels; level++) {
        unsigned lw = base_w >> level, lh = base_h >> level;
        unsigned cols = (lw + 3) / 4, rows = (lh + 3) / 4;
        unsigned stride = cols + (padded ? 3 : 0), bytes = block_size(format);
        unsigned offset = !strcmp(variant, "unaligned") ? block_size(format) : padded ? 256 : 0;
        const char *offset_text = getenv("BCN_UPLOAD_OFFSET");
        if (offset_text) {
            char *end;
            unsigned long long chosen = strtoull(offset_text, &end, 10);
            if ((!cuphead_size && !asset_size) || !offset_text[0] || *end || chosen > 16777216 || chosen % bytes) exit(2);
            offset = (unsigned)chosen;
        }
        if (cuphead_size) printf("bcn_upload_region offset=%u row_stride=%u\n", offset, stride * bytes);
        Buf upload = buf_new(offset + (VkDeviceSize)stride * (rows + 2) * bytes * slices +
                             (VkDeviceSize)(batch_count - 1) * 524288 + 256, 0);
        memset(upload.map, 0xa5, (size_t)upload.size);
        rng_state = 0x12345678u + level;
        for (unsigned slice = 0; slice < slices; slice++) {
        for (unsigned by = 0; by < rows; by++) {
            for (unsigned bx = 0; bx < cols; bx++) {
                unsigned slice_rows = padded ? rows + 2 : rows;
                uint8_t *block = upload.map + offset + (((size_t)slice * slice_rows + by) * stride + bx) * bytes;
                if (input_blocks)
                    memcpy(block, input_blocks + input_level_offset +
                        (((size_t)slice * rows + by) * cols + bx) * bytes, bytes);
                else
                    make_block(block, format, (slice * rows + by) * cols + bx);
                if (level == selected && slice == selected_slice) {
                    uint8_t decoded[64];
                    float hdr[64];
                    decode_block(block, sample_format, decoded);
                    if (floating) {
                        if (pattern_signed(format)) decode_signed_float(block, format, hdr);
                        else decompress_rgb_float(4, 4, block, 16, hdr, 64, sample_format == VK_FORMAT_BC6H_SFLOAT_BLOCK);
                    }
                    for (unsigned y = 0; y < 4; y++) {
                        for (unsigned x = 0; x < 4; x++) {
                            unsigned px = bx * 4 + x, py = by * 4 + y;
                            if (px < w && py < h) {
                                size_t p = (size_t)py * w + px;
                                if (floating) memcpy(expected + p * 16, hdr + (y * 4 + x) * 4, 16);
                                else memcpy(expected + p * 4, decoded + (y * 4 + x) * 4, 4);
                            }
                        }
                    }
                }
        }
        }
        }
        input_level_offset += (size_t)cols * rows * bytes * slices;
        if (cuphead_size && getenv("TMPDIR")) {
            char path[1024];
            if ((unsigned)snprintf(path, sizeof(path), "%s/source-upload.blocks", getenv("TMPDIR")) >= sizeof(path)) exit(1);
            FILE *source = fopen(path, "wb");
            if (!source) exit(1);
            size_t count = fwrite(upload.map + offset, 1, 524288, source);
            if (fclose(source) || count != 524288) exit(1);
        }
        for (unsigned batch = 1; batch < batch_count; batch++) {
            rng_state = 0xabbacafeu + batch;
            for (unsigned block = 0; block < 32768; block++)
                make_block(upload.map + offset + (size_t)batch * 524288 + block * 16, format, block);
        }
        if (cuphead_size) printf("bcn_upload_batch count=%u primary=first\n", batch_count);
        if (uncompressed_control) {
            drop_buffer(&upload);
            upload = buf_new((VkDeviceSize)lw*lh*4+512, 0);
            if (input_pixels) {
                FILE *pixels = fopen(input_pixels, "rb");
                if (!pixels || fread(expected, 1, pixel_bytes, pixels) != pixel_bytes || fgetc(pixels) != EOF) exit(1);
                if (ferror(pixels) || fclose(pixels)) exit(1);
            }
            memcpy(upload.map+256, expected, pixel_bytes);
            offset = 256;
        }
        VkCommandBuffer cb = batch_mips ? mip_batch_cb : probe_upload_begin();
        for (unsigned batch = 0; batch < batch_count; batch++) {
        Img *destination = batch ? &batch_images[batch - 1] : &texture;
        if (!level) barrier(cb, destination, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkBufferImageCopy copy = {.bufferOffset = offset, .bufferRowLength = padded && !uncompressed_control ? stride * 4 : 0,
            .bufferImageHeight = padded && !uncompressed_control ? (rows + 2) * 4 : 0,
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level, 0, arraycase ? slices : 1},
            .imageExtent = {lw, lh, volumecase ? slices : 1}};
        copy.bufferOffset += (VkDeviceSize)batch * 524288;
        VkBufferImageCopy regions[4];
        unsigned region_count = multi_region ? 4 : 1;
        for (unsigned part = 0; part < region_count; part++) {
            regions[part] = copy;
            if (multi_region) {
                unsigned x = (part & 1) * 64, y = (part >> 1) * 64;
                regions[part].bufferOffset += ((VkDeviceSize)(y / 4) * stride + x / 4) * bytes;
                regions[part].imageOffset = (VkOffset3D){(int)x, (int)y, 0};
                regions[part].imageExtent = (VkExtent3D){64, 64, 1};
            }
        }
        if (copy_buffer_to_image2) {
            VkBufferImageCopy2 modern_regions[4];
            for (unsigned part = 0; part < region_count; part++)
                modern_regions[part] = (VkBufferImageCopy2){.sType = VK_STRUCTURE_TYPE_BUFFER_IMAGE_COPY_2,
                    .bufferOffset = regions[part].bufferOffset, .bufferRowLength = regions[part].bufferRowLength,
                    .bufferImageHeight = regions[part].bufferImageHeight, .imageSubresource = regions[part].imageSubresource,
                    .imageOffset = regions[part].imageOffset, .imageExtent = regions[part].imageExtent};
            VkCopyBufferToImageInfo2 info = {.sType = VK_STRUCTURE_TYPE_COPY_BUFFER_TO_IMAGE_INFO_2,
                .srcBuffer = upload.buf, .dstImage = destination->img,
                .dstImageLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                .regionCount = region_count, .pRegions = modern_regions};
            copy_buffer_to_image2(cb, &info);
        } else {
            vkCmdCopyBufferToImage(cb, upload.buf, destination->img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, region_count, regions);
        }
        }
        if (batch_mips) retained_uploads[level] = upload;
        else {
            if (probe_async_upload) probe_upload_finish(cb, &texture);
            else finish(cb);
            drop_buffer(&upload);
        }
    }
    if (batch_mips) {
        finish(mip_batch_cb);
        for (unsigned level = 0; level < levels; level++) drop_buffer(&retained_uploads[level]);
    }
    if (subblocks) {
        if (format != VK_FORMAT_BC7_UNORM_BLOCK && format != VK_FORMAT_BC7_SRGB_BLOCK) exit(2);
        const unsigned positions[5][2] = {{4,0},{0,4},{4,4},{12,4},{8,4}};
        Buf changes = buf_new(256+5*16+256, 0);
        memset(changes.map, 0xa5, (size_t)changes.size);
        VkCommandBuffer update = cb_begin();
        rng_state = 0x8bc70001u;
        for (unsigned i = 0; i < 5; i++) {
            uint8_t *block = changes.map+256+16*i, decoded[64];
            make_block(block, format, 1000+i);
            decode_block(block, sample_format, decoded);
            for (unsigned y = 0; y < 4; y++) for (unsigned x = 0; x < 4; x++)
                memcpy(expected+((positions[i][1]+y)*w+positions[i][0]+x)*4, decoded+(y*4+x)*4, 4);
            VkBufferImageCopy copy = {.bufferOffset=256+16*i,
                .imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
                .imageOffset={(int)positions[i][0],(int)positions[i][1],0},.imageExtent={4,4,1}};
            if (copy_buffer_to_image2) {
                VkBufferImageCopy2 region = {.sType=VK_STRUCTURE_TYPE_BUFFER_IMAGE_COPY_2,
                    .bufferOffset=copy.bufferOffset,.imageSubresource=copy.imageSubresource,
                    .imageOffset=copy.imageOffset,.imageExtent=copy.imageExtent};
                VkCopyBufferToImageInfo2 info = {.sType=VK_STRUCTURE_TYPE_COPY_BUFFER_TO_IMAGE_INFO_2,
                    .srcBuffer=changes.buf,.dstImage=texture.img,.dstImageLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                    .regionCount=1,.pRegions=&region};
                copy_buffer_to_image2(update, &info);
            } else vkCmdCopyBufferToImage(update, changes.buf, texture.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
        }
        finish(update);drop_buffer(&changes);
        printf("bcn_subblocks updates=5 extent=4x4 overlapping_astc_blocks=1 api=%s\n",upload_api);
    }
    if (imagecopy || blockcopy) {
        Img destination = img_new(format, w, h, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
        Img blocks = {0};
        VkCommandBuffer cb = cb_begin();
        barrier(cb, &texture, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        barrier(cb, &destination, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkImageCopy copy = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, selected, 0, 1},
            .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .extent = {w, h, 1}};
        if (blockcopy) {
            blocks = img_new(block_size(format) == 8 ? VK_FORMAT_R32G32_UINT : VK_FORMAT_R32G32B32A32_UINT,
                (w + 3) / 4, (h + 3) / 4, 1, 1, VK_SAMPLE_COUNT_1_BIT,
                VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
            barrier(cb, &blocks, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            vkCmdCopyImage(cb, texture.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                blocks.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
            barrier(cb, &blocks, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            copy.extent = (VkExtent3D){(w + 3) / 4, (h + 3) / 4, 1};
        }
        vkCmdCopyImage(cb, blockcopy ? blocks.img : texture.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            destination.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
        finish(cb);
        if (blockcopy) drop_image(&blocks);
        drop_image(&texture);
        texture = destination;
    }
    VkCommandBuffer cb = cb_begin();
    barrier(cb, &texture, probe_async_upload ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL :
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    finish(cb);
    if (swizzle || alias) {
        if (!bc6_view) vkDestroyImageView(dev, texture.view, NULL);
        VkImageView original_view = texture.view;
        VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = texture.img, .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = uncompressed_control ? VK_FORMAT_R8G8B8A8_UNORM : sample_format,
            .components = swizzle ? (VkComponentMapping){VK_COMPONENT_SWIZZLE_A, VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_G, VK_COMPONENT_SWIZZLE_B} : (VkComponentMapping){0},
            .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, levels, 0, 1}};
        VKC(vkCreateImageView(dev, &vi, NULL, &texture.view));
        /* Keep both BC6H signedness views alive while sampling the alternate. */
        texture.sview = bc6_view ? original_view : texture.view;
        for (size_t p = 0; swizzle && !paired_bc6h && p < (size_t)w * h; p++) {
            uint8_t rgba[4];
            memcpy(rgba, expected + p * 4, 4);
            expected[p * 4] = rgba[3]; expected[p * 4 + 1] = rgba[0];
            expected[p * 4 + 2] = rgba[1]; expected[p * 4 + 3] = rgba[2];
        }
    }
    VkSampler sampler = border ? smp_new((SmpDesc){.filter=VK_FILTER_LINEAR,
        .mip=VK_SAMPLER_MIPMAP_MODE_NEAREST, .addr=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
        .border=border_white ? VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE : VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK}) :
        anisotropic ? smp_new((SmpDesc){.filter=VK_FILTER_LINEAR,
        .mip=VK_SAMPLER_MIPMAP_MODE_LINEAR, .addr=VK_SAMPLER_ADDRESS_MODE_REPEAT, .aniso=16.0f}) :
        filtered_mip ? smp_new((SmpDesc){.filter=VK_FILTER_LINEAR,
            .mip=VK_SAMPLER_MIPMAP_MODE_LINEAR, .addr=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE}) :
        smp_simple(linear ? VK_FILTER_LINEAR : VK_FILTER_NEAREST);
    if (reduction) {
        vkDestroySampler(dev, sampler, NULL);
        VkSamplerReductionModeCreateInfo mode = {
            .sType = VK_STRUCTURE_TYPE_SAMPLER_REDUCTION_MODE_CREATE_INFO,
            .reductionMode = reduce_max ? VK_SAMPLER_REDUCTION_MODE_MAX : VK_SAMPLER_REDUCTION_MODE_MIN};
        VkSamplerCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, .pNext = &mode,
            .magFilter = VK_FILTER_LINEAR, .minFilter = VK_FILTER_LINEAR,
            .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
            .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
            .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
            .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
            .maxLod = VK_LOD_CLAMP_NONE};
        VKC(vkCreateSampler(dev, &ci, NULL, &sampler));
    }
    Target target = target_begin(floating ? VK_FORMAT_R32G32B32A32_SFLOAT : VK_FORMAT_R8G8B8A8_UNORM, w, h);
    PipeDesc pd = pipe_defaults(target.rp, "fstri.vert",
        material ? "tex-material.frag" : arraycase ? "bcn-array.frag" : volumecase ? "bcn-volume.frag" : "tex.frag", 1);
    if (material == 7)
        blend_set(&pd.blend[0], VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
            VK_BLEND_OP_ADD, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, VK_BLEND_OP_ADD);
    VkPipeline pipeline = pipe_new(&pd);
    vkCmdBindPipeline(target.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    ds_bind(target.cb, ds_new(texture.view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    float pc[16] = {0, 0, 1.0f / w, 1.0f / h, linear ? 0.0031f : 0, linear ? 0.0023f : 0,
                   filtered_mip ? (float)selected - 0.5f : (float)selected, anisotropic ? 2 : 1};
    pc[8] = volumecase ? ((float)selected_slice + 0.5f) / slices : (float)selected_slice;
    if (reduction) { pc[4] = 0.5f / w; pc[5] = 0.5f / h; }
    if (border) { pc[4] = -0.125f; pc[5] = 0.125f; }
    if (material) pc[7] = (float)material;
    if (material >= 1 && material <= 5) {
        pc[4] = 0.375f / w;
        pc[5] = 0.25f / h;
    }
    push(target.cb, pc);
    vkCmdDraw(target.cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(target.cb);
    finish(target.cb);
    Buf readback = buf_new(pixel_bytes + 512, 0);
    read_image(&target.rt, &readback, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    unsigned wrong = 0, exact_diff = 0, max_delta = 0, guards = 0, first = 0, channel_max[4] = {0};
    double channel_sum[4] = {0};
    unsigned native_tolerance = pattern_base(format) == VK_FORMAT_BC1_RGBA_UNORM_BLOCK ||
        pattern_base(format) == VK_FORMAT_BC2_UNORM_BLOCK || pattern_base(format) == VK_FORMAT_BC3_UNORM_BLOCK ? 2 : 1;
    const VkFormat base_format = pattern_base(format);
    const bool rgb565_srgb = pattern_srgb(format) &&
        (base_format == VK_FORMAT_BC1_RGBA_UNORM_BLOCK || base_format == VK_FORMAT_BC2_UNORM_BLOCK ||
         base_format == VK_FORMAT_BC3_UNORM_BLOCK);
    /* Xclipse rounds BC1-3 RGB565 palette interpolation differently from the CPU oracle.
     * The sRGB transfer curve expands that one-code source difference to at most four
     * linear UNORM output levels. */
    if (rgb565_srgb)
        native_tolerance = 4;
    /* Sampler interpolation uses implementation-defined fixed-point precision. */
    if (linear && native_tolerance < 2)
        native_tolerance = 2;
    const char *reference_dir = getenv("BCN_REFERENCE_DIR");
    bool stock_oracle = reference_dir && (pattern_base(format) == VK_FORMAT_BC1_RGBA_UNORM_BLOCK ||
        pattern_base(format) == VK_FORMAT_BC2_UNORM_BLOCK || pattern_base(format) == VK_FORMAT_BC3_UNORM_BLOCK);
    if (stock_oracle) {
        char path[1024];
        int length = snprintf(path, sizeof(path), "%s/%s-%s.rgba", reference_dir, name, variant);
        if (length < 0 || (size_t)length >= sizeof(path)) exit(1);
        FILE *reference = fopen(path, "rb");
        if (!reference) exit(1);
        size_t count = fread(expected, 1, pixel_bytes, reference);
        int extra = fgetc(reference), error = ferror(reference), closed = fclose(reference);
        if (count != pixel_bytes || extra != EOF || error || closed) exit(1);
        native_tolerance = 0;
    }
    /* The CPU decoder above produces texels. Apply the actual sampler's
     * bilinear footprint before comparing a linear-filtered UNORM image.
     * sRGB texels were already converted to linear by the decoder, so the
     * footprint is applied in linear space as the sampler does; the 8-bit
     * quantization of those texels stays within the one-level tolerance.
     * Trilinear and signed/HDR filtering need another reference. */
    if (linear && !stock_oracle && !paired_bc6h) {
        if (filtered_mip || floating || pattern_signed(format) ||
            format == VK_FORMAT_BC6H_UFLOAT_BLOCK || format == VK_FORMAT_BC6H_SFLOAT_BLOCK)
            exit(2);
        uint8_t *texels = malloc(pixel_bytes);
        if (!texels) exit(1);
        memcpy(texels, expected, pixel_bytes);
        for (unsigned y = 0; y < h; y++) for (unsigned x = 0; x < w; x++) {
            float sx = ((x + 0.5f) * pc[2] + pc[4]) * w - 0.5f;
            float sy = ((y + 0.5f) * pc[3] + pc[5]) * h - 0.5f;
            int ix = (int)floorf(sx), iy = (int)floorf(sy);
            float fx = sx - ix, fy = sy - iy;
            unsigned x0 = (unsigned)fminf(w - 1, fmaxf(0, ix));
            unsigned x1 = (unsigned)fminf(w - 1, fmaxf(0, ix + 1));
            unsigned y0 = (unsigned)fminf(h - 1, fmaxf(0, iy));
            unsigned y1 = (unsigned)fminf(h - 1, fmaxf(0, iy + 1));
            for (unsigned ch = 0; ch < 4; ch++) {
                float a = texels[((size_t)y0 * w + x0) * 4 + ch];
                float b = texels[((size_t)y0 * w + x1) * 4 + ch];
                float c = texels[((size_t)y1 * w + x0) * 4 + ch];
                float d = texels[((size_t)y1 * w + x1) * 4 + ch];
                expected[((size_t)y * w + x) * 4 + ch] =
                    (uint8_t)lroundf((a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy);
            }
        }
        free(texels);
    }
    unsigned hdr_above_one = 0, hdr_negative = 0;
    if (reduction && !stock_oracle) {
        uint8_t *source = malloc(pixel_bytes);
        if (!source) exit(1);
        memcpy(source, expected, pixel_bytes);
        for (unsigned y = 0; y < h; y++) for (unsigned x = 0; x < w; x++) {
            unsigned next_x = x + 1 < w ? x + 1 : x, next_y = y + 1 < h ? y + 1 : y;
            size_t pixels[4] = {(size_t)y * w + x, (size_t)y * w + next_x,
                                (size_t)next_y * w + x, (size_t)next_y * w + next_x};
            for (unsigned ch = 0; ch < 4; ch++) {
                if (floating) {
                    float result; memcpy(&result, source + pixels[0] * 16 + ch * 4, 4);
                    for (unsigned i = 1; i < 4; i++) {
                        float value; memcpy(&value, source + pixels[i] * 16 + ch * 4, 4);
                        result = reduce_max ? fmaxf(result, value) : fminf(result, value);
                    }
                    memcpy(expected + ((size_t)y * w + x) * 16 + ch * 4, &result, 4);
                } else {
                    unsigned result = source[pixels[0] * 4 + ch];
                    for (unsigned i = 1; i < 4; i++) {
                        unsigned value = source[pixels[i] * 4 + ch];
                        if (reduce_max ? value > result : value < result) result = value;
                    }
                    expected[((size_t)y * w + x) * 4 + ch] = (uint8_t)result;
                }
            }
        }
        free(source);
    }
    float max_float_delta = 0;
    uint32_t first_expected = 0, first_actual = 0;
    for (size_t p = 0; !paired_bc6h && p < (size_t)w * h; p++) {
        bool bad = false, difference = false;
        for (unsigned ch = 0; ch < 4; ch++) {
            if (floating) {
                float want, got;
                memcpy(&want, expected + p * 16 + ch * 4, 4);
                memcpy(&got, readback.map + 256 + p * 16 + ch * 4, 4);
                hdr_above_one += ch < 3 && want > 1;
                hdr_negative += ch < 3 && want < 0;
                float delta = fabsf(got - want);
                max_float_delta = fmaxf(max_float_delta, delta);
                bad |= !isfinite(got) || delta > (pattern_signed(format) ? 0.0000002f : 0);
                difference |= got != want;
                continue;
            }
            int delta = abs((int)readback.map[256 + p * 4 + ch] - expected[p * 4 + ch]);
            max_delta = delta > (int)max_delta ? (unsigned)delta : max_delta;
            channel_max[ch] = delta > (int)channel_max[ch] ? (unsigned)delta : channel_max[ch];
            channel_sum[ch] += delta;
            bad |= delta > (int)native_tolerance;
            difference |= delta != 0;
        }
        exact_diff += difference;
        if (bad) {
            if (!wrong) {
                first = p;
                memcpy(&first_expected, expected + p * (floating ? 16 : 4), 4);
                memcpy(&first_actual, readback.map + 256 + p * (floating ? 16 : 4), 4);
            }
            wrong++;
        }
    }
    for (unsigned i = 0; i < 256; i++) guards += readback.map[i] != 0xa5 || readback.map[256 + pixel_bytes + i] != 0xa5;
    const char *output_dir = getenv("TMPDIR");
    if (output_dir) {
        char path[1024];
        int length = snprintf(path, sizeof(path), "%s/%s-%s.rgba", output_dir, name, variant);
        if (length < 0 || (size_t)length >= sizeof(path)) exit(1);
        FILE *file = fopen(path, "wb");
        if (!file) exit(1);
        size_t written = fwrite(readback.map + 256, 1, pixel_bytes, file);
        int closed = fclose(file);
        if (written != pixel_bytes || closed) exit(1);
        if (getenv("BCN_DUMP_REFERENCE")) {
            length = snprintf(path, sizeof(path), "%s/%s-%s.reference.rgba", output_dir, name, variant);
            if (length < 0 || (size_t)length >= sizeof(path)) exit(1);
            file = fopen(path, "wb");
            if (!file || fwrite(expected, 1, pixel_bytes, file) != pixel_bytes || fclose(file)) exit(1);
        }
    }
    if (paired_bc6h) {
        printf("bcn_capture=%s format=%s variant=%s size=%ux%u guard_violations=%u oracle=paired_gpu\n",
               guards ? "FAIL" : "READY", name, variant, w, h, guards);
    } else printf("bcn_pattern=%s format=%s variant=%s size=%ux%u wrong=%u exact_diff=%u max_delta=%u tolerance=%u guard_violations=%u first=%u expected=0x%08x actual=0x%08x hdr_above_one=%u hdr_negative=%u max_float_delta=%.9g oracle=%s gpu_tested=1 game_tested=0\n",
           wrong || guards ? "FAIL" : "PASS", name, variant, w, h, wrong, exact_diff, max_delta,
           floating ? 0 : native_tolerance, guards, first, first_expected, first_actual, hdr_above_one, hdr_negative,
           max_float_delta, stock_oracle ? "stock" : "cpu");
    if (!floating)
        printf("bcn_channels=%s variant=%s max=%u,%u,%u,%u mean=%.4f,%.4f,%.4f,%.4f\n", name, variant,
               channel_max[0], channel_max[1], channel_max[2], channel_max[3],
               channel_sum[0] / ((double)w * h), channel_sum[1] / ((double)w * h),
               channel_sum[2] / ((double)w * h), channel_sum[3] / ((double)w * h));
    if (dump_tiled) {
        if (!cuphead_size || format != VK_FORMAT_BC3_UNORM_BLOCK || !output_dir) exit(2);
        VkMemoryRequirements req;
        vkGetImageMemoryRequirements(dev, texture.img, &req);
        if (!req.size || req.size > 4 * 1024 * 1024) exit(2);
        void *mapped;
        VKC(vkMapMemory(dev, texture.mem, 0, req.size, 0, &mapped));
        char path[1024];
        int length = snprintf(path, sizeof(path), "%s/completed-image.tiled", output_dir);
        if (length < 0 || (size_t)length >= sizeof(path)) exit(2);
        FILE *file = fopen(path, "wb");
        if (!file) exit(1);
        const size_t written = fwrite(mapped, 1, (size_t)req.size, file);
        const int closed = fclose(file);
        vkUnmapMemory(dev, texture.mem);
        if (written != req.size || closed) exit(1);
        printf("bcn_tiled_capture bytes=%llu gpu_complete=1 coherent=1\n", (unsigned long long)req.size);
    }
    free(expected);
    free(input_blocks);
    total_wrong += wrong;
    total_guards += guards;
    VKC(vkResetDescriptorPool(dev, dpool, 0));
    vkDestroyPipeline(dev, pipeline, NULL);
    vkDestroyFramebuffer(dev, target.fb, NULL);
    vkDestroyRenderPass(dev, target.rp, NULL);
    vkDestroySampler(dev, sampler, NULL);
    drop_image(&target.rt);
    drop_image(&texture);
    for (unsigned i = 1; i < batch_count; i++) drop_image(&batch_images[i - 1]);
    for (unsigned i = 0; i < padding_count; i++) drop_image(&padding_images[i]);
    drop_buffer(&readback);
}

#include "vk-bcn-state.inc"
#include "vk-bcn-bench.inc"

#ifndef QUASAR_BCN_PATTERN_NO_MAIN
int main(int argc, char **argv)
{
    const char *names[] = {"bc1","bc2","bc3","bc4","bc5","bc7","bc1s","bc2s","bc3s","bc4sn","bc5sn","bc6u","bc6s","bc7s","bc1rgb","bc1rgbs"};
    const VkFormat formats[] = {VK_FORMAT_BC1_RGBA_UNORM_BLOCK, VK_FORMAT_BC2_UNORM_BLOCK,
        VK_FORMAT_BC3_UNORM_BLOCK, VK_FORMAT_BC4_UNORM_BLOCK, VK_FORMAT_BC5_UNORM_BLOCK, VK_FORMAT_BC7_UNORM_BLOCK,
        VK_FORMAT_BC1_RGBA_SRGB_BLOCK, VK_FORMAT_BC2_SRGB_BLOCK, VK_FORMAT_BC3_SRGB_BLOCK,
        VK_FORMAT_BC4_SNORM_BLOCK, VK_FORMAT_BC5_SNORM_BLOCK, VK_FORMAT_BC6H_UFLOAT_BLOCK,
        VK_FORMAT_BC6H_SFLOAT_BLOCK, VK_FORMAT_BC7_SRGB_BLOCK, VK_FORMAT_BC1_RGB_UNORM_BLOCK, VK_FORMAT_BC1_RGB_SRGB_BLOCK};
    if (argc != 5 && argc != 6) return 2;
    bool extended = !strcmp(argv[4], "linear") || !strcmp(argv[4], "aniso") || !strcmp(argv[4], "floatview") ||
        !strcmp(argv[4], "min") || !strcmp(argv[4], "max") ||
        !strcmp(argv[4], "mipfilter") || !strcmp(argv[4], "viewalias") ||
        !strcmp(argv[4], "gather-r") || !strcmp(argv[4], "gather-g") || !strcmp(argv[4], "gather-b") ||
        !strcmp(argv[4], "gather-a") || !strcmp(argv[4], "gather-swizzle") || !strcmp(argv[4], "alpha-test") ||
        !strcmp(argv[4], "alpha-blend") || !strcmp(argv[4], "alpha-derivative") ||
        !strcmp(argv[4], "sample-grad") || !strcmp(argv[4], "sample-bias") ||
        !strcmp(argv[4], "mipbatch") || !strcmp(argv[4], "multiregion") ||
        !strcmp(argv[4], "border-white") || !strcmp(argv[4], "border-black") ||
        !strcmp(argv[4], "border-swizzle");
    if (!extended && (strcmp(argv[4], "tight") && strcmp(argv[4], "padded") && strcmp(argv[4], "mip") && strcmp(argv[4], "state") && strcmp(argv[4], "unaligned") && strcmp(argv[4], "tiny") && strcmp(argv[4], "imagecopy") && strcmp(argv[4], "blockcopy") && strcmp(argv[4], "subblocks") && strcmp(argv[4], "float") && strcmp(argv[4], "array") && strcmp(argv[4], "volume") && strcmp(argv[4], "swizzle") && strcmp(argv[4], "bench") && strcmp(argv[4], "drawbench") && strcmp(argv[4], "cuphead"))) return 2;
    if (argc == 6) {
        upload_api = argv[5];
        if (strcmp(upload_api, "legacy") && strcmp(upload_api, "core") && strcmp(upload_api, "khr")) return 2;
        if (!strcmp(upload_api, "core")) probe_api_version = VK_API_VERSION_1_3;
        if (!strcmp(upload_api, "khr")) {
            static const char *extensions[] = {VK_KHR_COPY_COMMANDS_2_EXTENSION_NAME, VK_KHR_BIND_MEMORY_2_EXTENSION_NAME};
            probe_device_extensions = extensions;
            probe_device_extension_count = ARRAY_LEN(extensions);
        }
    }
    unsigned format;
    for (format = 0; format < ARRAY_LEN(names) && strcmp(argv[3], names[format]); format++) {}
    if (format == ARRAY_LEN(names)) return 2;
    if (!strcmp(argv[4], "min") || !strcmp(argv[4], "max")) {
        /* Vulkan 1.2 promotes minmax; Samsung need not enumerate its EXT name.
         * The samplerFilterMinmax feature must still be queried and enabled. */
        if (probe_api_version < VK_API_VERSION_1_2) probe_api_version = VK_API_VERSION_1_2;
        probe_filter_minmax = true;
    }
    const char *async_upload = getenv("BCN_UPLOAD_QUEUE");
    if (async_upload) {
        if (strcmp(async_upload, "compute") || strcmp(argv[4], "cuphead") || strcmp(argv[3], "bc3")) return 2;
        probe_async_upload = true;
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    init_vulkan(argv[1]);
    if (strcmp(upload_api, "legacy")) {
        copy_buffer_to_image2 = (PFN_vkCmdCopyBufferToImage2)vkGetDeviceProcAddr(dev,
            !strcmp(upload_api, "core") ? "vkCmdCopyBufferToImage2" : "vkCmdCopyBufferToImage2KHR");
        if (!copy_buffer_to_image2) { printf("bcn_upload=SKIP api=%s missing_entrypoint=1\n", upload_api); return 3; }
    }
    printf("bcn_upload api=%s instance_api=%u\n", upload_api, probe_api_version);
    PFN_vkGetPhysicalDeviceFormatProperties2 query2 = (PFN_vkGetPhysicalDeviceFormatProperties2)gipa(inst, "vkGetPhysicalDeviceFormatProperties2");
    VkFormatProperties legacy; vkGetPhysicalDeviceFormatProperties(phys, formats[format], &legacy);
    VkFormatProperties3 modern3 = {.sType=VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_3};
    VkFormatProperties2 modern = {.sType=VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2, .pNext=&modern3};
    if (!query2) return 1;
    query2(phys, formats[format], &modern);
    bool queries_equal = !memcmp(&legacy,&modern.formatProperties,sizeof(legacy)) &&
        (modern3.optimalTilingFeatures & 0x7fffffffull) == legacy.optimalTilingFeatures &&
        (modern3.linearTilingFeatures & 0x7fffffffull) == legacy.linearTilingFeatures &&
        (modern3.bufferFeatures & 0x7fffffffull) == legacy.bufferFeatures;
    printf("bcn_queries=%s format=%s properties2=1 properties3=1 legacy_opt=0x%x modern_opt=0x%x modern3_opt=0x%llx\n",
        queries_equal?"PASS":"FAIL",names[format],legacy.optimalTilingFeatures,modern.formatProperties.optimalTilingFeatures,
        (unsigned long long)modern3.optimalTilingFeatures);
    if (!queries_equal) return 1;
    if (probe_filter_minmax &&
        !(modern3.optimalTilingFeatures & VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_FILTER_MINMAX_BIT)) {
        printf("bcn_pattern=SKIP format=%s unsupported_minmax=1\n", names[format]);
        return 3;
    }
#define BCN_LOAD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    EXTRA_FUNCS(BCN_LOAD)
    probe_upload_setup();
    VkFormat base = pattern_base(formats[format]);
    bool native_bc = base == VK_FORMAT_BC1_RGBA_UNORM_BLOCK || base == VK_FORMAT_BC2_UNORM_BLOCK ||
        base == VK_FORMAT_BC3_UNORM_BLOCK;
    bool uncompressed_control = getenv("BCN_UNCOMPRESSED_CONTROL") != NULL;
    VkFormat sampled_format = uncompressed_control ? VK_FORMAT_R8G8B8A8_UNORM : formats[format];
    if ((!feats.textureCompressionBC && !native_bc && !uncompressed_control) ||
        !(fmt_features(sampled_format, false) & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT)) {
        printf("bcn_pattern=SKIP format=%s unsupported=1\n", names[format]);
        return 3;
    }
    if (!strcmp(argv[4], "bench") || !strcmp(argv[4], "drawbench")) bcn_bench(formats[format], names[format], !strcmp(argv[4], "drawbench"));
    else if (!strcmp(argv[4], "state")) state_case(formats[format]);
    else pattern_case(formats[format], names[format], argv[4]);
    probe_upload_cleanup();
    vkDestroyDevice(dev, NULL);
    return total_wrong || total_guards ? 1 : 0;
}

#endif
