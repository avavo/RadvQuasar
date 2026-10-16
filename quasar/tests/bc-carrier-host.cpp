/* SPDX-License-Identifier: MIT */
#include "quasar_bc_decode.h"
#include "quasar_bc_encode.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

static uint32_t state = 0x94040219;
static uint32_t next_word()
{
   state ^= state << 13; state ^= state >> 17; state ^= state << 5;
   return state;
}

static int decode_eac(const uint32_t words[4], bool snorm, unsigned pixel)
{
   uint8_t bytes[8];
   memcpy(bytes, words, 8);
   int base = snorm ? std::max(-127, int(int8_t(bytes[0]))) : bytes[0];
   uint64_t indices = 0;
   for (unsigned i = 2; i < 8; ++i) indices = (indices << 8) | bytes[i];
   unsigned x = pixel % 4, y = pixel / 4;
   unsigned index = (indices >> (45 - 3 * (x * 4 + y))) & 7;
   int multiplier = bytes[1] >> 4;
   int value = base * 8 + (snorm ? 0 : 4) +
      qce_eac[(bytes[1] & 15) * 8 + index] * (multiplier ? multiplier * 8 : 1);
   return std::clamp(value, snorm ? -1023 : 0, snorm ? 1023 : 2047);
}

int main()
{
   for (unsigned sign = 0; sign < 2; ++sign) {
      uint64_t squared_error = 0;
      unsigned peak = 0, components = 0;
      for (unsigned block = 0; block < 2048; ++block) {
         uint32_t words[4] = {next_word(), next_word(), next_word(), next_word()};
         int decoded[64];
         quasar_bc_decode(words, sign, decoded);
         int values[16];
         for (unsigned pixel = 0; pixel < 16; ++pixel)
            values[pixel] = decoded[4 * pixel] * (sign ? 1023 : 2047) / (sign ? 4445 : 8925);
         uint32_t encoded[4];
         quasar_encode_eac(values, sign, encoded);
         if (sign && (encoded[0] & 255) == 128) return 1;
         if (encoded[2] || encoded[3]) return 2;
         for (unsigned pixel = 0; pixel < 16; ++pixel) {
            int got = decode_eac(encoded, sign, pixel);
            if (got < (sign ? -1023 : 0) || got > (sign ? 1023 : 2047)) return 3;
            unsigned delta = unsigned(std::abs(got - values[pixel]));
            peak = std::max(peak, delta);
            squared_error += delta * delta;
            ++components;
         }
      }
      printf("eac_quality sign=%u blocks=2048 peak_11bit=%u rmse_11bit=%.6f approximate_peak_8bit=%.6f\n",
             sign, peak, sqrt(double(squared_error) / components), peak * 255.0 / (sign ? 1023 : 2047));
      for (int constant = sign ? -1023 : 0; constant <= (sign ? 1023 : 2047); constant += 17) {
         int values[16]; std::fill(values, values + 16, constant);
         uint32_t encoded[4]; quasar_encode_eac(values, sign, encoded);
         for (unsigned pixel = 1; pixel < 16; ++pixel)
            if (decode_eac(encoded, sign, pixel) != decode_eac(encoded, sign, 0)) return 4;
      }
   }
   for (unsigned value = 0; value < 256; ++value) {
      int pixels[64];
      for (unsigned pixel = 0; pixel < 16; ++pixel)
         for (unsigned channel = 0; channel < 4; ++channel) pixels[4 * pixel + channel] = value;
      uint32_t encoded[4]; quasar_encode_bc3(pixels, encoded);
      if ((encoded[0] & 65535) != (value | (value << 8)) || encoded[1] != 0 || encoded[3] != 0) return 5;
   }
   puts("carrier_host=PASS blocks=4096 constant_eac_cases=242 constant_bc3_cases=256 quality_is_lossy=1");
}
