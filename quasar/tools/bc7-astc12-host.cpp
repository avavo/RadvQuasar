/* SPDX-License-Identifier: MIT */
#include "quasar_astc_bc7_12x12.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wsign-compare"
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#include "util/format/texcompress_bptc_tmp.h"
#pragma clang diagnostic pop

int main(int argc, char **argv)
{
   if (argc != 6) return 2;
   const unsigned width = static_cast<unsigned>(std::strtoul(argv[3], nullptr, 10));
   const unsigned height = static_cast<unsigned>(std::strtoul(argv[4], nullptr, 10));
   if (!width || !height || width > 4096 || height > 4096) return 2;
   std::ifstream input(argv[1], std::ios::binary);
   if (!input) return 2;
   std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(input)), {});
   std::vector<unsigned char> rgba(static_cast<size_t>(width)*height*4);
   if (!std::strcmp(argv[5], "bc7")) {
      const size_t size = static_cast<size_t>((width+3)/4)*((height+3)/4)*16;
      if (bytes.size() != size) return 2;
      decompress_rgba_unorm(width, height, bytes.data(), ((width+3)/4)*16, rgba.data(), width*4);
   } else if (!std::strcmp(argv[5], "rgba")) {
      if (bytes.size() != rgba.size()) return 2;
      rgba = bytes;
   } else return 2;
   std::ofstream output(argv[2], std::ios::binary);
   if (!output) return 2;
   const unsigned char header[16] = {0x13,0xab,0xa1,0x5c,12,12,1,
      static_cast<unsigned char>(width),static_cast<unsigned char>(width>>8),0,
      static_cast<unsigned char>(height),static_cast<unsigned char>(height>>8),0,1,0,0};
   output.write(reinterpret_cast<const char *>(header),sizeof(header));
   unsigned count = 0;
   for (unsigned y=0;y<height;y+=12) for (unsigned x=0;x<width;x+=12) {
      uint pixels[576];
      for (unsigned row=0;row<12;row++) for (unsigned column=0;column<12;column++)
         for (unsigned c=0;c<4;c++) pixels[(row*12+column)*4+c] =
            rgba[(static_cast<size_t>(std::min(y+row,height-1))*width+std::min(x+column,width-1))*4+c];
      const AstcBlock encoded = quasar_astc_bc7_12x12(pixels);
      output.write(reinterpret_cast<const char *>(encoded.word),sizeof(encoded.word));
      count++;
   }
   output.close();
   if (!output) return 1;
   std::printf("bc7_astc12_host=PASS width=%u height=%u blocks=%u input=%s\n",width,height,count,argv[5]);
   return 0;
}
