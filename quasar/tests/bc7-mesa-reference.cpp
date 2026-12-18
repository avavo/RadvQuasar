/* SPDX-License-Identifier: MIT */
/* Compare all Quasar BC7 decoding paths with Mesa's independent BPTC decoder. */
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <strings.h>
#include "util/format/texcompress_bptc_tmp.h"
#include "quasar_bc_decode.h"

int main()
{
   uint32_t random = 0x12345678u;
   unsigned errors[8] = {}, tested[8] = {};
   for (unsigned n = 0; n < 80000; ++n) {
      uint32_t words[4];
      for (auto &word : words) {
         random ^= random << 13;
         random ^= random >> 17;
         random ^= random << 5;
         word = random;
      }
      const unsigned mode = n % 8;
      words[0] = (words[0] & ~((1u << (mode + 1)) - 1u)) | (1u << mode);
      int decoded[64] = {};
      quasar_bc_bc7(words, decoded);
      const auto prepared = quasar_bc7_prepare(words);
      for (int pixel = 0; pixel < 16; ++pixel) {
         uint8_t reference[4];
         int direct[4], cached[4];
         fetch_rgba_unorm_from_block(reinterpret_cast<const uint8_t *>(words), reference, pixel);
         quasar_bc7_pixel(words, pixel, direct);
         quasar_bc7_state_pixel(prepared, words, pixel, cached);
         bool mismatch = false;
         for (int channel = 0; channel < 4; ++channel)
            mismatch |= decoded[4 * pixel + channel] != reference[channel] ||
                        direct[channel] != reference[channel] || cached[channel] != reference[channel];
         ++tested[mode];
         if (mismatch && errors[mode]++ == 0)
            std::printf("mode %u block %u pixel %d words %08x %08x %08x %08x\n",
                        mode, n, pixel, words[0], words[1], words[2], words[3]);
      }
   }
   unsigned total_errors = 0;
   for (unsigned mode = 0; mode < 8; ++mode) {
      std::printf("BC7 mode %u: %u mismatched texels / %u\n", mode, errors[mode], tested[mode]);
      total_errors += errors[mode];
   }
   return total_errors ? 1 : 0;
}
