/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_ASTC_HDR_H
#define QUASAR_ASTC_HDR_H
#include "bc_astc_pack.h"
#ifdef __cplusplus
#define QHDR_INPUT const uint half_rgb[48]
#define QHDR_OUTPUT AstcBlock &block
#define QHDR_VALUES const uint values[48]
#define QHDR_ENDPOINTS const uint endpoints[6]
#define QHDR_SCORE uint &score
#else
#define QHDR_INPUT uint half_rgb[48]
#define QHDR_OUTPUT out AstcBlock block
#define QHDR_VALUES uint values[48]
#define QHDR_ENDPOINTS uint endpoints[6]
#define QHDR_SCORE out uint score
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

bool quasar_astc_hdr4x4_base(QHDR_INPUT, uint width, uint height, QHDR_OUTPUT)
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
   uint palette[24];
   for (uint q = 0u; q < 8u; q++) {
      uint w = q*9u+(q >= 4u ? 1u : 0u);
      for (uint c = 0u; c < 3u; c++)
         palette[3u*q+c] = (decoded[2u*c]*(64u-w)+decoded[2u*c+1u]*w+32u) >> 6u;
   }
   for (uint i = 0u; i < 16u; i++) {
      uint best = 0xffffffffu, rank = 0u;
      for (uint q = 0u; q < 8u; q++) {
         uint error = 0u;
         for (uint c = 0u; c < 3u; c++) {
            uint v = palette[3u*q+c];
            int d = int(v)-int(values[3u*i+c]); error += uint(d*d);
         }
         if (error < best) { best = error; rank = q; }
      }
      astc_write(block,128u-3u*(i+1u),bitfieldReverse(rank) >> 29u,3u);
   }
   return true;
}

uint quasar_astc_hdr_unquant160(uint value)
{
   uint m = value & 31u, a = (m & 1u)*511u;
   uint b = ((m >> 1u) << 5u) | (m >> 4u);
   return (a & 128u) | ((((value >> 5u)*6u+b)^a) >> 2u);
}

uint quasar_astc_hdr_quant160(uint value)
{
   uint reflected = value >= 128u ? 255u-value : value;
   uint center = (reflected*5u+4u)/8u;
   center = center < 80u ? center : 79u;
   uint best = 0u, error = 0xffffffffu;
   for (uint i = 0u; i < 3u; i++) {
      uint rank = center+i;
      rank = rank > 0u ? rank-1u : 0u;
      rank = rank < 80u ? rank : 79u;
      uint q = 2u*(rank/5u)+32u*(rank%5u);
      if (value >= 128u) q ^= 1u;
      uint decoded = quasar_astc_hdr_unquant160(q);
      uint distance = decoded > value ? decoded-value : value-decoded;
      if (distance < error) { error = distance; best = q; }
   }
   return best;
}

AstcBlock quasar_astc_hdr_candidate(QHDR_VALUES, QHDR_ENDPOINTS, bool dual, uint component, QHDR_SCORE)
{
   AstcBlock block;
   for (uint i = 0u; i < 4u; i++) block.word[i] = 0u;
   block.word[0] = (dual ? 0x442u : 0x242u) | (11u << 13u);
   uint ep[8], decoded[6];
   for (uint i = 0u; i < 8u; i++) ep[i] = 0u;
   for (uint c = 0u; c < 3u; c++) for (uint side = 0u; side < 2u; side++) {
      uint shift = c == 2u ? 5u : 4u;
      uint value = (endpoints[2u*c+side]+(1u << (shift-1u))) >> shift;
      value |= c == 2u ? 128u : 0u;
      ep[2u*c+side] = dual ? quasar_astc_hdr_quant160(value) : value;
      uint unpacked = dual ? quasar_astc_hdr_unquant160(ep[2u*c+side]) : astc_endpoint_value(value, false);
      decoded[2u*c+side] = (unpacked & (c == 2u ? 127u : 255u)) << shift;
   }
   if (dual) {
      uint offset = 17u;
      for (uint group = 0u; group < 2u; group++) {
         uint first = group*3u;
         uint index = (ep[first] >> 5u)+5u*(ep[first+1u] >> 5u)+25u*(ep[first+2u] >> 5u);
         uint quint = astc_quints[index];
         for (uint j = 0u; j < 3u; j++) {
            astc_write(block, offset, ep[first+j], 5u); offset += 5u;
            uint bits = j == 0u ? 3u : 2u;
            astc_write(block, offset, quint >> (j == 0u ? 0u : j == 1u ? 3u : 5u), bits);
            offset += bits;
         }
      }
      astc_write(block, 62u, component, 2u);
   } else {
      astc_write_endpoints(block, ep, 6u, false);
   }
   uint palette[48];
   for (uint q = 0u; q < (dual ? 4u : 16u); q++) {
      uint w = dual ? (q == 0u ? 0u : q == 1u ? 21u : q == 2u ? 43u : 64u) :
               q < 4u ? q*4u : q < 8u ? q*4u+1u : q < 12u ? q*4u+3u : q*4u+4u;
      for (uint c = 0u; c < 3u; c++)
         palette[3u*q+c] = (decoded[2u*c]*(64u-w)+decoded[2u*c+1u]*w+32u) >> 6u;
   }
   score = 0u;
   for (uint i = 0u; i < 16u; i++) for (uint plane = 0u; plane < (dual ? 2u : 1u); plane++) {
      uint minimum = 0xffffffffu, rank = 0u;
      for (uint q = 0u; q < (dual ? 4u : 16u); q++) {
         uint error = 0u;
         for (uint c = 0u; c < 3u; c++) {
            if (dual && ((c == component) != (plane == 1u))) continue;
            uint v = palette[3u*q+c];
            int delta = int(v)-int(values[3u*i+c]); error += uint(delta*delta);
         }
         if (error < minimum) { minimum = error; rank = q; }
      }
      score += minimum;
      uint bits = dual ? 2u : 4u;
      uint position = dual ? 2u*i+plane : i;
      astc_write(block, 128u-bits*(position+1u), bitfieldReverse(rank) >> (32u-bits), bits);
   }
   return block;
}

uint quasar_astc_hdr_field(AstcBlock block, uint offset, uint bits)
{
   uint value = block.word[offset >> 5u] >> (offset & 31u);
   if ((offset & 31u)+bits > 32u) value |= block.word[(offset >> 5u)+1u] << (32u-(offset & 31u));
   return value & ((1u << bits)-1u);
}

bool quasar_astc_hdr4x4(QHDR_INPUT, uint width, uint height, QHDR_OUTPUT)
{
   if (!quasar_astc_hdr4x4_base(half_rgb, width, height, block)) return false;
   if (block.word[0] == 0xfffffffcu && block.word[1] == 0xffffffffu) return true;
   uint values[48], low[3], high[3];
   for (uint c = 0u; c < 3u; c++) { low[c] = 4095u; high[c] = 0u; }
   for (uint i = 0u; i < 16u; i++) {
      uint x = i%4u < width ? i%4u : width-1u;
      uint y = i/4u < height ? i/4u : height-1u;
      for (uint c = 0u; c < 3u; c++) {
         uint value = quasar_astc_hdr_from_half(half_rgb[3u*(4u*y+x)+c]) >> 4u;
         values[3u*i+c] = value;
         low[c] = value < low[c] ? value : low[c];
         high[c] = value > high[c] ? value : high[c];
      }
   }
   uint endpoints[6], best_error = 0u;
   for (uint c = 0u; c < 3u; c++) for (uint side = 0u; side < 2u; side++) {
      uint v = quasar_astc_hdr_field(block, 17u+16u*c+8u*side, 8u);
      endpoints[2u*c+side] = (v & (c == 2u ? 127u : 255u)) << (c == 2u ? 5u : 4u);
   }
   for (uint i = 0u; i < 16u; i++) {
      uint q = bitfieldReverse(quasar_astc_hdr_field(block, 128u-3u*(i+1u), 3u)) >> 29u;
      uint w = q*9u+(q >= 4u ? 1u : 0u);
      for (uint c = 0u; c < 3u; c++) {
         int delta = int((endpoints[2u*c]*(64u-w)+endpoints[2u*c+1u]*w+32u) >> 6u)-int(values[3u*i+c]);
         best_error += uint(delta*delta);
      }
   }
   uint error;
   AstcBlock candidate = quasar_astc_hdr_candidate(values, endpoints, false, 0u, error);
   if (error < best_error) { best_error = error; block = candidate; }
   for (uint component = 0u; component < 3u; component++) {
      if (low[component] == high[component]) continue;
      uint first = 0u, second = 0u;
      for (uint pass = 0u; pass < 2u; pass++) {
         uint maximum = 0u;
         for (uint i = 0u; i < 16u; i++) {
            uint distance = 0u;
            for (uint c = 0u; c < 3u; c++) {
               if (c == component) continue;
               int delta = int(values[3u*i+c])-int(values[3u*first+c]); distance += uint(delta*delta);
            }
            if (distance > maximum) { maximum = distance; second = i; }
         }
         if (pass == 0u) first = second;
      }
      for (uint c = 0u; c < 3u; c++) {
         endpoints[2u*c] = c == component ? low[c] : values[3u*first+c];
         endpoints[2u*c+1u] = c == component ? high[c] : values[3u*second+c];
      }
      candidate = quasar_astc_hdr_candidate(values, endpoints, true, component, error);
      if (error < best_error) { best_error = error; block = candidate; }
   }
   return true;
}
#undef QHDR_INPUT
#undef QHDR_OUTPUT
#undef QHDR_VALUES
#undef QHDR_ENDPOINTS
#undef QHDR_SCORE
#endif
