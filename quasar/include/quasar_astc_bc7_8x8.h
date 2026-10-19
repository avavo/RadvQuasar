/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_ASTC_BC7_8X8_H
#define QUASAR_ASTC_BC7_8X8_H
#include "bc_astc_pack.h"
#ifdef __cplusplus
#define QASTC8_INPUT const uint (&pixels)[256]
#else
#define QASTC8_INPUT
#endif

AstcBlock quasar_astc_bc7_8x8(QASTC8_INPUT)
{
   uint low[4], high[4];
   for (uint c = 0u; c < 4u; c++) { low[c] = 255u; high[c] = 0u; }
   for (uint i = 0u; i < 64u; i++) for (uint c = 0u; c < 4u; c++) {
      uint value = pixels[4u*i+c];
      low[c] = value < low[c] ? value : low[c];
      high[c] = value > high[c] ? value : high[c];
   }
   if (low[0] == high[0] && low[1] == high[1] && low[2] == high[2] && low[3] == high[3]) {
      AstcBlock solid;
      solid.word[0] = 0xfffffdfcu; solid.word[1] = 0xffffffffu;
      solid.word[2] = low[0] * 257u | (low[1] * 257u << 16u);
      solid.word[3] = low[2] * 257u | (low[3] * 257u << 16u);
      return solid;
   }
   uint first = 0u, second = 0u;
   for (uint pass = 0u; pass < 2u; pass++) {
      uint maximum = 0u;
      for (uint i = 0u; i < 64u; i++) {
         uint distance = 0u;
         for (uint c = 0u; c < 3u; c++) {
            int delta = int(pixels[4u*i+c]) - int(pixels[4u*first+c]);
            distance += uint(delta*delta);
         }
         if (distance > maximum) { maximum = distance; second = i; }
      }
      if (pass == 0u) first = second;
   }
   bool alpha = low[3] < 255u;
   uint ep[8], decoded[8], weights[32];
   for (uint c = 0u; c < 3u; c++) {
      ep[2u*c] = pixels[4u*first+c]; ep[2u*c+1u] = pixels[4u*second+c];
   }
   ep[6] = low[3]; ep[7] = high[3];
   uint left = 0u, right = 0u;
   for (uint c = 0u; c < 3u; c++) {
      left += astc_endpoint_value(ep[2u*c], alpha);
      right += astc_endpoint_value(ep[2u*c+1u], alpha);
   }
   if (left > right) for (uint c = 0u; c < 3u; c++) {
      uint value = ep[2u*c]; ep[2u*c] = ep[2u*c+1u]; ep[2u*c+1u] = value;
   }
   for (uint i = 0u; i < 8u; i++) decoded[i] = astc_endpoint_value(ep[i], alpha);
   for (uint i = 0u; i < 32u; i++) weights[i] = 0u;
   for (uint node = 0u; node < 16u; node++) {
      uint nx = (node % 4u) * 7u, ny = (node / 4u) * 7u;
      uint x = nx / 3u, y = ny / 3u, fx = nx % 3u, fy = ny % 3u;
      uint next_x = x < 7u ? x + 1u : x, next_y = y < 7u ? y + 1u : y;
      uint indices[4], factors[4], sample_value[4];
      indices[0] = y*8u+x; indices[1] = y*8u+next_x;
      indices[2] = next_y*8u+x; indices[3] = next_y*8u+next_x;
      factors[0] = (3u-fx)*(3u-fy); factors[1] = fx*(3u-fy);
      factors[2] = (3u-fx)*fy; factors[3] = fx*fy;
      for (uint c = 0u; c < 4u; c++) {
         uint value = 0u;
         for (uint i = 0u; i < 4u; i++) value += pixels[4u*indices[i]+c]*factors[i];
         sample_value[c] = (value+4u)/9u;
      }
      int projection = 0, length = 0;
      for (uint c = 0u; c < 3u; c++) {
         int delta = int(decoded[2u*c+1u])-int(decoded[2u*c]);
         projection += (int(sample_value[c])-int(decoded[2u*c]))*delta;
         length += delta*delta;
      }
      int value = length == 0 ? 0 : (projection*255+length/2)/length;
      weights[alpha ? 2u*node : node] = uint(value < 0 ? 0 : value > 255 ? 255 : value);
      if (alpha) {
         int range = int(decoded[7])-int(decoded[6]);
         value = range == 0 ? 0 : ((int(sample_value[3])-int(decoded[6]))*255+range/2)/range;
         weights[2u*node+1u] = uint(value < 0 ? 0 : value > 255 ? 255 : value);
      }
   }
   return astc_pack_rgba_mode(ep, weights, alpha, alpha);
}
#undef QASTC8_INPUT
#endif
