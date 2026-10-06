#include "bc_astc_pack.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

static uint rng = 0x9400032u;
static uint next_byte()
{
   rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
   return rng & 255u;
}

static uint unquant_weight(uint weight, bool dual)
{
   uint q = (weight * (dual ? 771u : 3855u) + 32768u) >> 16u;
   const uint quant16[16] = {0,4,8,12,17,21,25,29,35,39,43,47,52,56,60,64};
   const uint quant4[4] = {0,21,43,64};
   return dual ? quant4[q] : quant16[q];
}

int main(int argc, char **argv)
{
   if (argc != 2) return 2;
   std::filesystem::create_directories(argv[1]);
   for (uint kind = 0; kind < 8; kind++) {
      std::vector<unsigned char> expected(64 * 128 * 4);
      const char *names[8] = {"rgb", "rgba", "bc4", "bc5", "quality_bc4", "quality_bc5", "quality_bc7_rgb", "quality_bc7_rgba"};
      auto base = std::filesystem::path(argv[1]) / names[kind];
      std::ofstream compressed(base.string() + ".astc", std::ios::binary);
      const unsigned char header[16] = {0x13, 0xab, 0xa1, 0x5c, 4, 4, 1, 64, 0, 0, 128, 0, 0, 1, 0, 0};
      compressed.write(reinterpret_cast<const char *>(header), 16);
      for (uint b = 0; b < 512; b++) {
         uint ep[8], weights[32];
         for (uint c = 0; c < 4; c++) {
            uint a = b < 256 ? b : next_byte();
            uint z = b < 256 ? b : next_byte();
            ep[2*c] = std::min(a, z); ep[2*c+1] = std::max(a, z);
         }
         if (kind == 0) ep[6] = ep[7] = 255;
         for (uint i = 0; i < 32; i++) weights[i] = b < 256 ? (i % 16) * 17u : next_byte();
         uint pixels[64];
         uint channels = kind == 4 ? 1u : kind == 5 ? 2u : 4u;
         for (uint i = 0; i < 16; i++) {
            for (uint c = 0; c < 4; c++) {
               uint value = b < 256 ? b : next_byte();
               if (kind == 4 || kind == 5) value = b < 256 ? b : ((next_byte() % 8) * 255u + 3u) / 7u;
               if (kind == 6 && c == 3) value = 255;
               pixels[4*i+c] = value;
            }
         }
         AstcBlock block = kind < 2 ? astc_pack_rgba(ep, weights, kind == 1) :
            kind < 4 ? astc_pack_rgtc(ep, weights, kind == 3) : astc_encode_ldr(pixels, channels);
         compressed.write(reinterpret_cast<const char *>(block.word), 16);
         for (uint i = 0; i < 16; i++) {
            uint x = (b % 16) * 4 + (i % 4), y = (b / 16) * 4 + (i / 4);
            for (uint c = 0; c < 4; c++) {
               if (kind >= 4) {
                  uint value = pixels[4*i+c];
                  if (kind == 4 || kind == 5) value = c == 3 ? (kind == 4 ? 255 : pixels[4*i+1]) : pixels[4*i];
                  expected[4 * (y * 64 + x) + c] = static_cast<unsigned char>(value);
                  continue;
               }
               uint low = ep[2*c], high = ep[2*c+1];
               uint wi = weights[i];
               if (kind == 1) wi = weights[2*i + (c == 3)];
               if (kind == 2) { low = c == 3 ? 255 : ep[0]; high = c == 3 ? 255 : ep[1]; }
               if (kind == 3) { low = c == 3 ? ep[2] : ep[0]; high = c == 3 ? ep[3] : ep[1]; wi = weights[2*i + (c == 3)]; }
               uint w = unquant_weight(wi, kind == 1 || kind == 3);
               expected[4 * (y * 64 + x) + c] = static_cast<unsigned char>((low * (64-w) + high * w + 32) / 64);
            }
         }
      }
      std::ofstream raw(base.string() + ".rgba", std::ios::binary);
      raw.write(reinterpret_cast<const char *>(expected.data()), expected.size());
   }
   return 0;
}
