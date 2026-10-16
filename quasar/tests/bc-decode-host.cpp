/* SPDX-License-Identifier: MIT */
#include "quasar_bc_decode.h"
#include "bc-reference.h"
#include <algorithm>

static uint64_t random_state = 0x32112389aabbccddull;
static uint32_t random_word(void)
{
   random_state ^= random_state << 13;
   random_state ^= random_state >> 7;
   random_state ^= random_state << 17;
   return uint32_t(random_state);
}
int main(void)
{
   uint words[4]; int decoded[64];
   unsigned bc7_modes[9] = {}, bc6_modes[2][32] = {};
   for (unsigned format = 4; format <= 6; ++format) {
      for (unsigned block = 0; block < 100000; ++block) {
         for (unsigned i = 0; i < 4; ++i) words[i] = random_word();
         if (format == 6) {
            unsigned mode = 0;
            while (mode < 8 && !(words[0] & (1u << mode))) ++mode;
            ++bc7_modes[mode];
         } else {
            unsigned mode = words[0] & 3;
            if (mode > 1) mode = words[0] & 31;
            ++bc6_modes[format - 4][mode];
         }
         quasar_bc_decode(words, format, decoded);
         if (format == 6) {
            uint8_t reference[64];
            decompress_rgba_unorm_block(4, 4, reinterpret_cast<uint8_t *>(words), reference, 16);
            quasar_bc7_state state = quasar_bc7_prepare(words);
            for (unsigned pixel = 0; pixel < 16; ++pixel) {
               int rgba[4]; quasar_bc7_pixel(words, pixel, rgba);
               for (unsigned channel = 0; channel < 4; ++channel)
                  if (rgba[channel] != reference[pixel * 4 + channel]) {
                     fprintf(stderr, "BC7 pixel mismatch block=%u pixel=%u channel=%u\n", block, pixel, channel);
                     return 10;
                  }
               quasar_bc7_state_pixel(state, words, pixel, rgba);
               for (unsigned channel = 0; channel < 4; ++channel)
                  if (rgba[channel] != reference[pixel * 4 + channel]) return 11;
            }
            for (unsigned i = 0; i < 64; ++i) {
               if (decoded[i] != reference[i]) {
                  fprintf(stderr, "BC7 mismatch block=%u component=%u got=%d wanted=%u word0=%08x\n", block, i, decoded[i], reference[i], words[0]);
                  return 1;
               }
            }
         } else {
            uint16_t reference[64];
            decompress_rgb_fp16_block(4, 4, reinterpret_cast<uint8_t *>(words), reference, 32, format == 5);
            for (unsigned pixel = 0; pixel < 16; ++pixel) {
               int rgb[3]; quasar_bc6_pixel(words, format == 5, pixel, rgb);
               for (unsigned channel = 0; channel < 3; ++channel)
                  if (rgb[channel] != reference[pixel * 4 + channel]) return 7;
            }
            for (unsigned i = 0; i < 64; ++i) {
               if ((i & 3) == 3) { if (decoded[i] != 0x3c00) return 3; continue; }
               if (decoded[i] != reference[i]) {
                  fprintf(stderr, "BC6 mismatch format=%u block=%u component=%u got=%x wanted=%x word0=%08x\n", format, block, i, decoded[i], reference[i], words[0]);
                  return 2;
               }
            }
         }
      }
   }
   for (unsigned mode = 0; mode < 9; ++mode)
      if (!bc7_modes[mode]) return 8;
   for (unsigned sign = 0; sign < 2; ++sign)
   for (unsigned mode = 0; mode < 32; ++mode)
      if ((mode < 2 || (mode & 3) > 1) && !bc6_modes[sign][mode]) return 9;
   for (unsigned signedness = 0; signedness < 2; ++signedness)
   for (unsigned a = 0; a < 256; ++a)
   for (unsigned b = 0; b < 256; ++b) {
      uint64_t payload = a | (uint64_t(b) << 8);
      for (unsigned pixel = 0; pixel < 16; ++pixel) payload |= uint64_t(pixel & 7) << (16 + 3 * pixel);
      memcpy(words, &payload, 8); words[2] = words[3] = 0;
      quasar_bc_decode(words, signedness, decoded);
      uint8_t reference_block[8]; memcpy(reference_block, words, 8);
      if (signedness && reference_block[0] == 128) reference_block[0] = 129;
      if (signedness && reference_block[1] == 128) reference_block[1] = 129;
      for (unsigned pixel = 0; pixel < 16; ++pixel) {
         int expected;
         if (signedness) {
            int8_t value;
            ref_signed_fetch_texel_rgtc(0, reinterpret_cast<int8_t *>(reference_block), pixel % 4, pixel / 4, &value, 1);
            expected = value;
         } else {
            uint8_t value;
            ref_unsigned_fetch_texel_rgtc(0, reference_block, pixel % 4, pixel / 4, &value, 1);
            expected = value;
         }
         if (decoded[pixel * 4] / 35 != expected) return 4;
      }
   }
   puts("PASS bc_decode bptc_random_blocks=300000 bc7_modes=8 bc7_reserved=1 bc6_modes_per_sign=14 bc6_reserved_per_sign=4 bptc_rgb_bc7_exact=PASS rgtc_endpoint_pairs=131072 alpha_reserved_bc6=FP16_ONE");
   return 0;
}
