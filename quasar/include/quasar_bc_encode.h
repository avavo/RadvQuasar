/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_BC_ENCODE_H
#define QUASAR_BC_ENCODE_H
#ifdef __cplusplus
#include <cstdint>
typedef uint32_t uint;
#define QCE_FN static inline
#define QCE_RGBA(name) const int name[64]
#define QCE_VALUES(name) const int name[16]
#define QCE_OUT(name) uint name[4]
#define QCE_MODIFIERS static const int
#else
#define QCE_FN
#define QCE_RGBA(name) int name[64]
#define QCE_VALUES(name) int name[16]
#define QCE_OUT(name) out uint name[4]
#define QCE_MODIFIERS const int
#endif

/* EAC modifier values are format constants from the Khronos Data Format
 * Specification, section ETC2/EAC. No precomputed fitting LUT is used. */
#ifdef __cplusplus
QCE_MODIFIERS qce_eac[128] = {
#else
QCE_MODIFIERS qce_eac[128] = int[128](
#endif
   -3,-6,-9,-15,2,5,8,14, -3,-7,-10,-13,2,6,9,12,
   -2,-5,-8,-13,1,4,7,12, -2,-4,-6,-13,1,3,5,12,
   -3,-6,-8,-12,2,5,7,11, -3,-7,-9,-11,2,6,8,10,
   -4,-7,-8,-11,3,6,7,10, -3,-5,-8,-11,2,4,7,10,
   -2,-6,-8,-10,1,5,7,9, -2,-5,-8,-10,1,4,7,9,
   -2,-4,-8,-10,1,3,7,9, -2,-5,-7,-10,1,4,6,9,
   -3,-4,-7,-10,2,3,6,9, -1,-2,-3,-10,0,1,2,9,
   -4,-6,-8,-9,3,5,7,8, -3,-5,-7,-9,2,4,6,8
#ifdef __cplusplus
};
#else
);
#endif

QCE_FN int qce_min(int a, int b) { return a < b ? a : b; }
QCE_FN int qce_max(int a, int b) { return a > b ? a : b; }
QCE_FN int qce_clamp(int a, int lo, int hi) { return qce_min(qce_max(a, lo), hi); }

QCE_FN uint
quasar_encode_565(int r, int g, int b)
{
   return uint((r * 31 + 127) / 255) << 11 |
          uint((g * 63 + 127) / 255) << 5 | uint((b * 31 + 127) / 255);
}

QCE_FN void
quasar_encode_bc3(QCE_RGBA(pixels), QCE_OUT(words))
{
   int amin = 255, amax = 0, pair_a = 0, pair_b = 0, distance = -1;
   for (int i = 0; i < 16; ++i) {
      amin = qce_min(amin, pixels[4 * i + 3]);
      amax = qce_max(amax, pixels[4 * i + 3]);
      for (int j = 0; j < i; ++j) {
         int sum = 0;
         for (int c = 0; c < 3; ++c) {
            int delta = pixels[4 * i + c] - pixels[4 * j + c];
            sum += delta * delta;
         }
         if (sum > distance) { distance = sum; pair_a = i; pair_b = j; }
      }
   }
   words[0] = uint(amax) | uint(amin) << 8;
   words[1] = 0u;
   uint a = quasar_encode_565(pixels[4 * pair_a], pixels[4 * pair_a + 1], pixels[4 * pair_a + 2]);
   uint b = quasar_encode_565(pixels[4 * pair_b], pixels[4 * pair_b + 1], pixels[4 * pair_b + 2]);
   if (a < b) { uint swap_value = a; a = b; b = swap_value; }
   words[2] = a | b << 16;
   words[3] = 0u;
   int colors[12];
   for (int endpoint = 0; endpoint < 2; ++endpoint) {
      uint packed = endpoint == 0 ? a : b;
      int r = int(packed >> 11), g = int((packed >> 5) & 63u), blue = int(packed & 31u);
      colors[endpoint * 3] = (r << 3) | (r >> 2);
      colors[endpoint * 3 + 1] = (g << 2) | (g >> 4);
      colors[endpoint * 3 + 2] = (blue << 3) | (blue >> 2);
   }
   for (int c = 0; c < 3; ++c) {
      colors[6 + c] = (2 * colors[c] + colors[3 + c]) / 3;
      colors[9 + c] = (colors[c] + 2 * colors[3 + c]) / 3;
   }
   for (int i = 0; i < 16; ++i) {
      int best_error = 2147483647, best_index = 0;
      for (int index = 0; index < 8; ++index) {
         int value = index == 0 ? amax : index == 1 ? amin :
                     ((8 - index) * amax + (index - 1) * amin) / 7;
         int delta = value - pixels[4 * i + 3];
         if (delta * delta < best_error) { best_error = delta * delta; best_index = index; }
      }
      int bit = 16 + i * 3;
      words[bit / 32] |= uint(best_index) << uint(bit % 32);
      if (bit % 32 > 29) words[bit / 32 + 1] |= uint(best_index) >> uint(32 - bit % 32);
      best_error = 2147483647; best_index = 0;
      for (int index = 0; index < 4; ++index) {
         int sum = 0;
         for (int c = 0; c < 3; ++c) {
            int delta = pixels[4 * i + c] - colors[index * 3 + c];
            sum += delta * delta;
         }
         if (sum < best_error) { best_error = sum; best_index = index; }
      }
      words[3] |= uint(best_index) << uint(i * 2);
   }
}

QCE_FN int
quasar_eac_value(int base, int multiplier, int table, int selector, bool snorm)
{
   int scale = multiplier == 0 ? 1 : multiplier * 8;
   return qce_clamp(base * 8 + (snorm ? 0 : 4) + qce_eac[table * 8 + selector] * scale,
                    snorm ? -1023 : 0, snorm ? 1023 : 2047);
}

QCE_FN void
quasar_encode_eac(QCE_VALUES(pixels), bool snorm, QCE_OUT(words))
{
   int unique_values[16], counts[16], count = 0;
   int lo = snorm ? 1023 : 2047, hi = snorm ? -1023 : 0;
   for (int pixel = 0; pixel < 16; ++pixel) {
      int i = 0;
      while (i < count && unique_values[i] != pixels[pixel]) ++i;
      if (i == count) { unique_values[count] = pixels[pixel]; counts[count] = 0; ++count; }
      ++counts[i];
      lo = qce_min(lo, pixels[pixel]); hi = qce_max(hi, pixels[pixel]);
   }
   int best_error = 2147483647, best_peak = 2147483647;
   int best_base = 0, best_table = 0, best_multiplier = 0;
#ifndef __cplusplus
   [[dont_unroll]]
#endif
   for (int table = 0; table < 16; ++table) {
#ifndef __cplusplus
      [[dont_unroll]]
#endif
      for (int multiplier = 0; multiplier < 16; ++multiplier) {
         int scale = multiplier == 0 ? 1 : multiplier * 8;
         int center = (lo + hi - scale * (qce_eac[table * 8 + 3] + qce_eac[table * 8 + 7]) - (snorm ? 0 : 8)) / 16;
#ifndef __cplusplus
         [[dont_unroll]]
#endif
         for (int iteration = 0; iteration < 3; ++iteration) {
            int base = qce_clamp(center, snorm ? -127 : 0, snorm ? 127 : 255);
            int error = 0, peak = 0, residual = 0, weight = 0;
            for (int pixel = 0; pixel < count; ++pixel) {
               int nearest = 2147483647, selected = 0;
               for (int index = 0; index < 8; ++index) {
                  int delta = unique_values[pixel] - quasar_eac_value(base, multiplier, table, index, snorm);
                  if (delta * delta < nearest) { nearest = delta * delta; selected = index; }
               }
               error += nearest * counts[pixel];
               peak = qce_max(peak, nearest);
               int modifier = qce_eac[table * 8 + selected] * scale + (snorm ? 0 : 4);
               int raw = base * 8 + modifier;
               if (raw >= (snorm ? -1023 : 0) && raw <= (snorm ? 1023 : 2047)) {
                  residual += (unique_values[pixel] - modifier) * counts[pixel];
                  weight += counts[pixel];
               }
            }
            if (peak < best_peak || (peak == best_peak && error < best_error)) {
               best_peak = peak; best_error = error;
               best_base = base; best_table = table; best_multiplier = multiplier;
            }
            int next_base = weight == 0 ? base : (residual + (residual < 0 ? -4 : 4) * weight) / (8 * weight);
            center = next_base == base ? base + (iteration == 0 ? 1 : -1) : next_base;
         }
      }
   }
   words[0] = uint(best_base & 255) | uint(best_multiplier * 16 + best_table) << 8;
   words[1] = 0u; words[2] = 0u; words[3] = 0u;
   for (int pixel = 0; pixel < 16; ++pixel) {
      int nearest = 2147483647, selector = 0;
      for (int index = 0; index < 8; ++index) {
         int delta = pixels[pixel] - quasar_eac_value(best_base, best_multiplier, best_table, index, snorm);
         if (delta * delta < nearest) { nearest = delta * delta; selector = index; }
      }
      int bit = 45 - 3 * ((pixel % 4) * 4 + pixel / 4);
      for (int j = 0; j < 3; ++j) {
         int byte_index = 7 - (bit + j) / 8;
         words[byte_index / 4] |= uint((selector >> j) & 1) << uint((byte_index % 4) * 8 + (bit + j) % 8);
      }
   }
}
#undef QCE_FN
#undef QCE_RGBA
#undef QCE_VALUES
#undef QCE_OUT
#undef QCE_MODIFIERS
#endif
