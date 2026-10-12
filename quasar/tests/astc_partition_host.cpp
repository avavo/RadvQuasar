#include "bc_astc_pack.h"
#include <cstdio>

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    FILE *encoded = fopen(argv[1], "wb"), *reference = fopen(argv[2], "wb");
    if (!encoded || !reference) return 1;
    unsigned char header[16] = {0x13,0xab,0xa1,0x5c,4,4,1,64,0,0,32,0,0,1,0,0};
    unsigned char pixels_image[64*32*4];
    fwrite(header, 1, 16, encoded);
    for (unsigned block = 0; block < 128; block++) {
        uint pixels[64], score;
        uint mask = astc_bc7_partitions[block] >> 10;
        for (unsigned i = 0; i < 16; i++) {
            uint part = (mask >> i) & 1;
            for (unsigned c = 0; c < 4; c++) {
                unsigned value = part ? (c == 3 ? 255 : 204) : (c == 3 ? 0 : 34);
                pixels[4*i+c] = value;
                unsigned x = (block % 16)*4 + i%4, y = (block/16)*4 + i/4;
                pixels_image[4*(y*64+x)+c] = value;
            }
        }
        AstcBlock candidate = astc_encode_two_partitions(pixels, astc_bc7_partitions[block], score);
        if (score) return 1;
        fwrite(candidate.word, 1, 16, encoded);
    }
    fwrite(pixels_image, 1, sizeof(pixels_image), reference);
    int error = ferror(encoded) || ferror(reference);
    int closed = fclose(encoded) | fclose(reference);
    return error || closed;
}
