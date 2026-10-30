/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_ASTC_BC7_12X12_H
#define QUASAR_ASTC_BC7_12X12_H
#include "bc_astc_pack.h"
#ifdef __cplusplus
#define QASTC12_INPUT const uint (&pixels)[576]
#define QASTC12_UNROLL
#else
#define QASTC12_INPUT
#define QASTC12_UNROLL [[unroll]]
#endif

AstcBlock quasar_astc_bc7_12x12(QASTC12_INPUT)
{
   bool same_ends = true;
   QASTC12_UNROLL
   for (uint c = 0u; c < 4u; c++) same_ends = same_ends && pixels[c] == pixels[572u+c];
   if (same_ends) {
      uint difference = 0u;
      for (uint i = 1u; i < 143u; i++) {
         QASTC12_UNROLL
         for (uint c = 0u; c < 4u; c++) difference |= pixels[4u*i+c] ^ pixels[c];
      }
      if (difference == 0u) {
         AstcBlock solid;
         solid.word[0] = 0xfffffdfcu; solid.word[1] = 0xffffffffu;
         solid.word[2] = pixels[0] * 257u | (pixels[1] * 257u << 16u);
         solid.word[3] = pixels[2] * 257u | (pixels[3] * 257u << 16u);
         return solid;
      }
   }
   uint alpha_low = 255u, alpha_high = 0u;
   uint first = 0u, maximum = 0u;
   uint origin[3];
   QASTC12_UNROLL
   for (uint c = 0u; c < 3u; c++) origin[c] = pixels[c];
   for (uint i = 0u; i < 144u; i++) {
      uint value = pixels[4u*i+3u];
      alpha_low = value < alpha_low ? value : alpha_low;
      alpha_high = value > alpha_high ? value : alpha_high;
      uint distance = 0u;
      QASTC12_UNROLL
      for (uint c = 0u; c < 3u; c++) {
         int delta = int(pixels[4u*i+c]) - int(origin[c]);
         distance += uint(delta*delta);
      }
      if (distance > maximum) { maximum = distance; first = i; }
   }
   uint second = first;
   maximum = 0u;
   QASTC12_UNROLL
   for (uint c = 0u; c < 3u; c++) origin[c] = pixels[4u*first+c];
   for (uint i = 0u; i < 144u; i++) {
      uint distance = 0u;
      QASTC12_UNROLL
      for (uint c = 0u; c < 3u; c++) {
         int delta = int(pixels[4u*i+c]) - int(origin[c]);
         distance += uint(delta*delta);
      }
      if (distance > maximum) { maximum = distance; second = i; }
   }
   bool alpha = alpha_low < 255u;
   uint ep[8], decoded[8], weights[32];
   QASTC12_UNROLL
   for (uint c = 0u; c < 3u; c++) {
      ep[2u*c] = pixels[4u*first+c]; ep[2u*c+1u] = pixels[4u*second+c];
   }
   ep[6] = alpha_low; ep[7] = alpha_high;
   QASTC12_UNROLL
   for (uint i = 0u; i < 8u; i++) decoded[i] = astc_endpoint_value(ep[i], alpha);
   uint left = 0u, right = 0u;
   QASTC12_UNROLL
   for (uint c = 0u; c < 3u; c++) {
      left += decoded[2u*c];
      right += decoded[2u*c+1u];
   }
   if (left > right) for (uint c = 0u; c < 3u; c++) {
      uint value = ep[2u*c]; ep[2u*c] = ep[2u*c+1u]; ep[2u*c+1u] = value;
      value = decoded[2u*c]; decoded[2u*c] = decoded[2u*c+1u]; decoded[2u*c+1u] = value;
   }
   int direction[3], length = 0;
   QASTC12_UNROLL
   for (uint c = 0u; c < 3u; c++) {
      direction[c] = int(decoded[2u*c+1u])-int(decoded[2u*c]);
      length += direction[c]*direction[c];
   }
   int range = int(decoded[7])-int(decoded[6]);
   QASTC12_UNROLL
   for (uint i = 0u; i < 32u; i++) weights[i] = 0u;
   for (uint node = 0u; node < 16u; node++) {
      uint nx = (node % 4u) * 11u, ny = (node / 4u) * 11u;
      uint x = nx / 3u, y = ny / 3u, fx = nx % 3u, fy = ny % 3u;
      uint next_x = x < 11u ? x + 1u : x, next_y = y < 11u ? y + 1u : y;
      uint indices[4], factors[4], sample_value[4];
      indices[0] = y*12u+x; indices[1] = y*12u+next_x;
      indices[2] = next_y*12u+x; indices[3] = next_y*12u+next_x;
      factors[0] = (3u-fx)*(3u-fy); factors[1] = fx*(3u-fy);
      factors[2] = (3u-fx)*fy; factors[3] = fx*fy;
      QASTC12_UNROLL
      for (uint c = 0u; c < 4u; c++) {
         uint value = 0u;
         QASTC12_UNROLL
         for (uint i = 0u; i < 4u; i++) value += pixels[4u*indices[i]+c]*factors[i];
         sample_value[c] = (value+4u)/9u;
      }
      int projection = 0;
      QASTC12_UNROLL
      for (uint c = 0u; c < 3u; c++) {
         projection += (int(sample_value[c])-int(decoded[2u*c]))*direction[c];
      }
      int value = length == 0 ? 0 : (projection*255+length/2)/length;
      weights[alpha ? 2u*node : node] = uint(value < 0 ? 0 : value > 255 ? 255 : value);
      if (alpha) {
         value = range == 0 ? 0 : ((int(sample_value[3])-int(decoded[6]))*255+range/2)/range;
         weights[2u*node+1u] = uint(value < 0 ? 0 : value > 255 ? 255 : value);
      }
   }
   return astc_pack_rgba_mode(ep, weights, alpha, alpha);
}
#undef QASTC12_INPUT
#undef QASTC12_UNROLL
#endif
