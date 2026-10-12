#include "bc_astc_pack.h"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <cstring>
extern "C" int ffs(int value)
{
    return value ? __builtin_ctz(static_cast<unsigned>(value)) + 1 : 0;
}
#include "util/format/texcompress_bptc_tmp.h"

static uint random_state = 0x9400054u;
static uint random_byte()
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 17;
    random_state ^= random_state << 5;
    return random_state & 255u;
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    std::filesystem::create_directories(argv[1]);
    for (unsigned kind = 0; kind < 13; kind++) {
        std::string name = kind < 8 ? "bc7-mode" + std::to_string(kind) :
            kind == 8 ? "cutout" : kind == 9 ? "correlated-alpha" : kind == 10 ? "opposing-colours" :
            kind == 11 ? "bc5-palettes" : "bc5-normal-map";
        auto base = std::filesystem::path(argv[1]) / name;
        std::ofstream old_stream(base.string() + ".old.astc", std::ios::binary);
        std::ofstream new_stream(base.string() + ".new.astc", std::ios::binary);
        const unsigned char header[16] = {0x13,0xab,0xa1,0x5c,4,4,1,64,0,0,128,0,0,1,0,0};
        old_stream.write(reinterpret_cast<const char *>(header), 16);
        new_stream.write(reinterpret_cast<const char *>(header), 16);
        std::vector<unsigned char> expected(64 * 128 * 4);
        for (unsigned block = 0; block < 512; block++) {
            uint pixels[64];
            uint source = 0u;
            if (kind < 8) {
                unsigned char compressed[16], decoded[64];
                for (unsigned i = 0; i < 16; i++) compressed[i] = static_cast<unsigned char>(random_byte());
                compressed[0] = static_cast<unsigned char>((compressed[0] & ~((1u << (kind+1u))-1u)) | (1u << kind));
                memcpy(&source, compressed, sizeof(source));
                decompress_rgba_unorm(4, 4, compressed, 16, decoded, 16);
                for (unsigned i = 0; i < 64; i++) pixels[i] = decoded[i];
            } else if (kind >= 11) {
                for (unsigned c = 0; c < 2; c++) {
                    uint low = random_byte(), high = random_byte();
                    for (unsigned i = 0; i < 16; i++) {
                        uint selector = random_byte() & 7u;
                        pixels[4u*i+c] = kind == 12 ? (96u + random_byte()%65u) :
                            selector < 2 ? (selector ? high : low) : low > high ?
                            ((8u-selector)*low+(selector-1u)*high)/7u : selector < 6 ?
                            ((6u-selector)*low+(selector-1u)*high)/5u : selector == 6 ? 0u : 255u;
                    }
                }
                for (unsigned i = 0; i < 16; i++) { pixels[4u*i+2u] = 0u; pixels[4u*i+3u] = 255u; }
            } else {
                uint low[4], high[4];
                for (unsigned c = 0; c < 4; c++) { low[c] = random_byte(); high[c] = random_byte(); }
                for (unsigned i = 0; i < 16; i++) {
                    uint weight = i * 17u;
                    for (unsigned c = 0; c < 4; c++) pixels[4u*i+c] = (low[c]*(255u-weight)+high[c]*weight+127u)/255u;
                    if (kind == 8) pixels[4u*i+3u] = (i % 4u < 2u) ? 0u : 255u;
                    if (kind == 10) pixels[4u*i+3u] = 255u;
                }
            }
            AstcBlock old_block = astc_encode_ldr_box(pixels, kind >= 11 ? 2u : 4u);
            AstcBlock new_block = kind < 8 ? astc_encode_bc7(pixels, source) :
                astc_encode_ldr(pixels, kind >= 11 ? 2u : 4u);
            old_stream.write(reinterpret_cast<const char *>(old_block.word), 16);
            new_stream.write(reinterpret_cast<const char *>(new_block.word), 16);
            for (unsigned i = 0; i < 16; i++) {
                unsigned x = (block % 16) * 4 + (i % 4), y = (block / 16) * 4 + (i / 4);
                for (unsigned c = 0; c < 4; c++) expected[4u*(y*64u+x)+c] = static_cast<unsigned char>(pixels[4u*i+c]);
            }
        }
        std::ofstream raw(base.string() + ".rgba", std::ios::binary);
        raw.write(reinterpret_cast<const char *>(expected.data()), expected.size());
    }
    return 0;
}
