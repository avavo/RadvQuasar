/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_ASTC_HDR_H
#define QUASAR_ASTC_HDR_H
#include "bc_astc_pack.h"
#ifdef __cplusplus
#define QHDR_INPUT const uint half_rgb[48]
#define QHDR_OUTPUT AstcBlock &block
#else
#define QHDR_INPUT uint half_rgb[48]
#define QHDR_OUTPUT out AstcBlock block
#endif

uint quasar_astc_hdr_to_half(uint value)
{
   uint m = value & 2047u;
   uint t = m < 512u ? 3u*m : m >= 1536u ? 5u*m-2048u : 4u*m-512u;
   uint h = ((value >> 11u) << 10u) + (t >> 3u);
   return h < 0x7bffu ? h : 0x7bffu;
}

uint quasar_astc_hdr_from_half(uint value)
{
   uint t = (value & 1023u)*8u;
   uint m = t < 1536u ? (t+2u)/3u : t < 5632u ? (t+515u)/4u : (t+2052u)/5u;
   return ((value >> 10u) << 11u) | m;
}

bool quasar_astc_hdr4x4(QHDR_INPUT, uint width, uint height, QHDR_OUTPUT)
{
   for (uint i = 0u; i < 4u; i++) block.word[i] = 0u;
   if (width == 0u || width > 4u || height == 0u || height > 4u) return false;
   uint values[48], difference = 0u;
   for (uint i = 0u; i < 16u; i++) {
      uint x = i%4u < width ? i%4u : width-1u;
      uint y = i/4u < height ? i/4u : height-1u;
      for (uint c = 0u; c < 3u; c++) {
         uint h = half_rgb[3u*(4u*y+x)+c];
         if (h >= 0x7c00u) return false;
         difference |= h ^ half_rgb[c];
         values[3u*i+c] = quasar_astc_hdr_from_half(h) >> 4u;
      }
   }
   if (difference == 0u) {
      block.word[0] = 0xfffffffcu; block.word[1] = 0xffffffffu;
      block.word[2] = half_rgb[0] | (half_rgb[1] << 16u);
      block.word[3] = half_rgb[2] | 0x3c000000u;
      return true;
   }
   uint first = 0u, second = 0u;
   for (uint pass = 0u; pass < 2u; pass++) {
      uint maximum = 0u;
      for (uint i = 0u; i < 16u; i++) {
         uint distance = 0u;
         for (uint c = 0u; c < 3u; c++) {
            int d = int(values[3u*i+c])-int(values[3u*first+c]);
            distance += uint(d*d);
         }
         if (distance > maximum) { maximum = distance; second = i; }
      }
      if (pass == 0u) first = second;
   }
   uint ep[6], decoded[6];
   for (uint c = 0u; c < 3u; c++) for (uint side = 0u; side < 2u; side++) {
      uint shift = c == 2u ? 5u : 4u;
      uint v = (values[3u*(side == 0u ? first : second)+c]+(1u << (shift-1u))) >> shift;
      ep[2u*c+side] = v | (c == 2u ? 128u : 0u);
      decoded[2u*c+side] = v << shift;
   }
   block.word[0] = 0x53u | (11u << 13u);
   for (uint i = 0u; i < 6u; i++) astc_write(block,17u+8u*i,ep[i],8u);
   for (uint i = 0u; i < 16u; i++) {
      uint best = 0xffffffffu, rank = 0u;
      for (uint q = 0u; q < 8u; q++) {
         uint w = q*9u+(q >= 4u ? 1u : 0u), error = 0u;
         for (uint c = 0u; c < 3u; c++) {
            uint v = (decoded[2u*c]*(64u-w)+decoded[2u*c+1u]*w+32u) >> 6u;
            int d = int(v)-int(values[3u*i+c]); error += uint(d*d);
         }
         if (error < best) { best = error; rank = q; }
      }
      astc_write(block,128u-3u*(i+1u),bitfieldReverse(rank) >> 29u,3u);
   }
   return true;
}
#undef QHDR_INPUT
#undef QHDR_OUTPUT
#endif
