#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <cstdint>
#include <vector>
#include <vulkan/vulkan_core.h>
#include "bc_astc_pack.h"
extern "C" int ffs(int value)
{
    return value ? __builtin_ctz(static_cast<unsigned>(value)) + 1 : 0;
}
#include "util/format/texcompress_bptc_tmp.h"
static uint32_t rng_state;
#include "pattern_functions.h"

int main(int argc, char **argv)
{
    if (argc != 4) return 2;
    VkFormat format = !strcmp(argv[1], "bc5") ? VK_FORMAT_BC5_UNORM_BLOCK : VK_FORMAT_BC7_UNORM_BLOCK;
    bool mip = !strcmp(argv[2], "mip") || !strcmp(argv[2], "mipbatch");
    bool tight = !strcmp(argv[2], "tight") || !strcmp(argv[2], "blockcopy") || !strcmp(argv[2], "multiregion");
    unsigned level = mip ? 3 : 0;
    unsigned w = !strcmp(argv[2], "tiny") ? 1 : tight ? 128 : mip ? 64 : 257;
    unsigned h = !strcmp(argv[2], "tiny") ? 1 : tight ? 128 : mip ? 32 : 129;
    const char *input_path = getenv("BCN_INPUT_BLOCKS");
    const char *input_size = getenv("BCN_ASSET_SIZE");
    std::vector<uint8_t> input;
    if (input_path || input_size) {
        char tail;
        if (!input_path || !input_size || !tight ||
            sscanf(input_size, "%ux%u%c", &w, &h, &tail) != 2 || !w || !h || w > 4096 || h > 4096) return 2;
        input.resize((size_t)((w+3)/4)*((h+3)/4)*16);
        FILE *file = fopen(input_path, "rb");
        if (!file) return 1;
        size_t read = fread(input.data(), 1, input.size(), file);
        int extra = fgetc(file), error = ferror(file), closed = fclose(file);
        if (read != input.size() || extra != EOF || error || closed) return 1;
    }
    unsigned cols = (w+3)/4, rows = (h+3)/4, slices = !strcmp(argv[2], "array") ? 3 : 1;
    rng_state = 0x12345678u + level;
    std::vector<AstcBlock> blocks(cols*rows);
    for (unsigned slice = 0; slice < slices; slice++)
        for (unsigned by = 0; by < rows; by++) for (unsigned bx = 0; bx < cols; bx++) {
            uint8_t compressed[16], decoded[64];
            if (input_path) memcpy(compressed, input.data()+((size_t)by*cols+bx)*16, 16);
            else make_block(compressed, format, (slice*rows+by)*cols+bx);
            if (slice != slices-1) continue;
            decode_block(compressed, format, decoded);
            uint pixels[64];
            for (unsigned i = 0; i < 64; i++) pixels[i] = decoded[i];
            unsigned valid_x = w-bx*4 < 4 ? w-bx*4 : 4, valid_y = h-by*4 < 4 ? h-by*4 : 4;
            for (unsigned i = 0; i < 16; i++) {
                unsigned x = i%4 < valid_x ? i%4 : valid_x-1, y = i/4 < valid_y ? i/4 : valid_y-1;
                for (unsigned c = 0; c < 4; c++) pixels[4u*i+c] = pixels[4u*(y*4+x)+c];
            }
            uint32_t source;
            memcpy(&source, compressed, 4);
            blocks[by*cols+bx] = format == VK_FORMAT_BC5_UNORM_BLOCK ? astc_encode_ldr(pixels, 2u) : astc_encode_bc7(pixels, source);
        }
    unsigned char header[16] = {0x13,0xab,0xa1,0x5c,4,4,1,0,0,0,0,0,0,1,0,0};
    header[7] = w & 255; header[8] = w>>8;
    header[10] = h & 255; header[11] = h>>8;
    FILE *out = fopen(argv[3], "wb");
    if (!out) return 1;
    size_t first = fwrite(header, 1, 16, out);
    size_t second = fwrite(blocks.data(), 16, blocks.size(), out);
    return fclose(out) || first != 16 || second != blocks.size();
}
