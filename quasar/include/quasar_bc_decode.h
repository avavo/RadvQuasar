/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_BC_DECODE_H
#define QUASAR_BC_DECODE_H
#ifdef __cplusplus
#include <cstdint>
typedef uint32_t uint;
#define QBC_TABLE(name, count) static const uint name[count] = {
#define QBC_TABLE_END }
#define QBC_FN static inline
#define QBC_WORDS(name) const uint name[4]
#define QBC_RESULT(name) int name[64]
#define QBC_INOUT_RESULT(name) int name[64]
#define QBC_RGB_RESULT(name) int name[3]
#define QBC_REF(type, name) type &name
#else
#define QBC_TABLE(name, count) const uint name[count] = uint[count](
#define QBC_TABLE_END )
#define QBC_FN
#define QBC_WORDS(name) uint name[4]
#define QBC_RESULT(name) out int name[64]
#define QBC_INOUT_RESULT(name) inout int name[64]
#define QBC_RGB_RESULT(name) out int name[3]
#define QBC_REF(type, name) inout type name
#endif
#include "quasar_bc_tables.h"

QBC_FN uint
quasar_bc_field(QBC_WORDS(words), int offset, int bits)
{
   if (bits <= 0 || offset < 0 || offset + bits > 128)
      return 0u;
   int index = offset / 32, shift = offset % 32;
   uint value = words[index] >> uint(shift);
   if (shift + bits > 32)
      value |= words[index + 1] << uint(32 - shift);
   return bits == 32 ? value : value & ((1u << uint(bits)) - 1u);
}

QBC_FN int
quasar_bc_pull(QBC_WORDS(words), QBC_REF(int, cursor), int bits)
{
   int value = int(quasar_bc_field(words, cursor, bits));
   cursor += bits;
   return value;
}

QBC_FN int quasar_bc_signed(int value, int bits) { int sign = 1 << (bits - 1); return (value ^ sign) - sign; }

QBC_FN bool
quasar_bc_anchor(int subsets, int part, int pixel)
{
   if (pixel == 0)
      return true;
   if (subsets == 2)
      return pixel == int(qbc_anchor_0[part]);
   return subsets == 3 && (pixel == int(qbc_anchor_1[part]) || pixel == int(qbc_anchor_2[part]));
}

QBC_FN int
quasar_bc_mix(int a, int b, int index, int bits)
{
   int table = bits == 2 ? 0 : bits == 3 ? 4 : 12;
   int weight = int(qbc_weights[table + index]);
   return (a * (64 - weight) + b * weight + 32) >> 6;
}

QBC_FN void
quasar_bc_rgtc(QBC_WORDS(words), int channel, bool snorm, QBC_INOUT_RESULT(decoded))
{
   int bit = channel * 64;
   int a = int(quasar_bc_field(words, bit, 8));
   int b = int(quasar_bc_field(words, bit + 8, 8));
   if (snorm) {
      a = quasar_bc_signed(a, 8); b = quasar_bc_signed(b, 8);
      if (a == -128) a = -127;
      if (b == -128) b = -127;
   }
   int palette[8];
   palette[0] = a * 35; palette[1] = b * 35;
   for (int selector = 2; selector < 8; ++selector) {
      if (a > b)
         palette[selector] = (a * (8 - selector) + b * (selector - 1)) * 5;
      else if (selector < 6)
         palette[selector] = (a * (6 - selector) + b * (selector - 1)) * 7;
      else
         palette[selector] = selector == 6 ? (snorm ? -127 * 35 : 0) : (snorm ? 127 * 35 : 255 * 35);
   }
   for (int pixel = 0; pixel < 16; ++pixel)
      decoded[pixel * 4 + channel] = palette[quasar_bc_field(words, bit + 16 + pixel * 3, 3)];
}

QBC_FN void
quasar_bc_bc7(QBC_WORDS(words), QBC_INOUT_RESULT(decoded))
{
   int mode = 0;
   while (mode < 8 && (words[0] & (1u << uint(mode))) == 0u)
      ++mode;
   if (mode == 8)
      return;
   int base = mode * 8;
   int subsets = int(qbc_mode7[base]);
   int color_bits = int(qbc_mode7[base + 2]), alpha_bits = int(qbc_mode7[base + 3]);
   int pbits = int(qbc_mode7[base + 4]), primary_bits = int(qbc_mode7[base + 5]);
   int secondary_bits = int(qbc_mode7[base + 6]), flags = int(qbc_mode7[base + 7]);
   int cursor = mode + 1;
   int part = quasar_bc_pull(words, cursor, int(qbc_mode7[base + 1]));
   int rotation = (flags & 1) != 0 ? quasar_bc_pull(words, cursor, 2) : 0;
   int selection = (flags & 2) != 0 ? quasar_bc_pull(words, cursor, 1) : 0;
   int endpoints[24];
   for (int i = 0; i < 24; ++i) endpoints[i] = 255;
   for (int channel = 0; channel < 4; ++channel) {
      int bits = channel == 3 ? alpha_bits : color_bits;
      if (bits > 0)
         for (int endpoint = 0; endpoint < subsets * 2; ++endpoint)
            endpoints[endpoint * 4 + channel] = quasar_bc_pull(words, cursor, bits);
   }
   int shared_bit = 0;
   if (pbits != 0) {
      for (int endpoint = 0; endpoint < subsets * 2; ++endpoint) {
         if (pbits == 1 || (endpoint & 1) == 0)
            shared_bit = quasar_bc_pull(words, cursor, 1);
         for (int channel = 0; channel < (alpha_bits > 0 ? 4 : 3); ++channel)
            endpoints[endpoint * 4 + channel] = endpoints[endpoint * 4 + channel] * 2 + shared_bit;
      }
   }
   for (int endpoint = 0; endpoint < subsets * 2; ++endpoint) {
      for (int channel = 0; channel < 4; ++channel) {
         int bits = channel == 3 ? alpha_bits : color_bits;
         if (bits == 0) continue;
         bits += pbits != 0 ? 1 : 0;
         int value = endpoints[endpoint * 4 + channel];
         endpoints[endpoint * 4 + channel] = (value << (8 - bits)) | (value >> (2 * bits - 8));
      }
   }
   int indices[16];
   for (int pixel = 0; pixel < 16; ++pixel)
      indices[pixel] = quasar_bc_pull(words, cursor, primary_bits - (quasar_bc_anchor(subsets, part, pixel) ? 1 : 0));
   uint partitions = subsets == 2 ? qbc_partition_two[part] : subsets == 3 ? qbc_partition_three[part] : 0u;
   for (int pixel = 0; pixel < 16; ++pixel) {
      int second = secondary_bits == 0 ? indices[pixel] : quasar_bc_pull(words, cursor, secondary_bits - (pixel == 0 ? 1 : 0));
      int subset = int((partitions >> uint(pixel * 2)) & 3u);
      for (int channel = 0; channel < 4; ++channel) {
         bool alternate = secondary_bits > 0 && (channel == 3 ? selection == 0 : selection != 0);
         decoded[pixel * 4 + channel] = quasar_bc_mix(endpoints[subset * 8 + channel], endpoints[subset * 8 + 4 + channel],
                                                     alternate ? second : indices[pixel], alternate ? secondary_bits : primary_bits);
      }
      if (rotation > 0) {
         int temporary = decoded[pixel * 4 + rotation - 1];
         decoded[pixel * 4 + rotation - 1] = decoded[pixel * 4 + 3];
         decoded[pixel * 4 + 3] = temporary;
      }
   }
}

QBC_FN int
quasar_bc_unquantize(int value, int bits, bool snorm)
{
   if (snorm) {
      if (bits == 16) return value;
      int magnitude = value < 0 ? -value : value;
      int result = magnitude == 0 ? 0 : magnitude >= (1 << (bits - 1)) - 1 ? 32767 :
                   ((magnitude << 15) + 16384) >> (bits - 1);
      return value < 0 ? -result : result;
   }
   if (bits >= 15) return value;
   if (value == 0) return 0;
   if (value == (1 << bits) - 1) return 65535;
   return ((value << 15) + 16384) >> (bits - 1);
}

struct quasar_bc6_state {
   int endpoints[12];
   int cursor, endpoint_count, part, index_bits;
   bool valid;
};

QBC_FN quasar_bc6_state
quasar_bc6_prepare(QBC_WORDS(words), bool snorm)
{
   quasar_bc6_state state;
   state.valid = false; state.cursor = 0; state.endpoint_count = 2; state.part = 0; state.index_bits = 0;
   for (int i = 0; i < 12; ++i) state.endpoints[i] = 0;
   int mode = (words[0] & 2u) == 0u ? int(words[0] & 3u) : int(((words[0] >> 1) & 14u) | (words[0] & 1u)) + 2;
   int base = mode * 10;
   if (qbc_mode6[base] != 0u) return state;
   state.cursor = (words[0] & 2u) == 0u ? 2 : 5;
   int endpoint_bits = int(qbc_mode6[base + 3]);
   state.index_bits = int(qbc_mode6[base + 4]);
   for (int field = int(qbc_mode6[base + 8]); field < int(qbc_mode6[base + 9]); ++field) {
      int location = field * 4, bits = int(qbc_fields6[location + 2]);
      int raw = quasar_bc_pull(words, state.cursor, bits);
      if (qbc_fields6[location + 3] != 0u) {
         int reverse = 0;
         for (int bit = 0; bit < bits; ++bit) reverse = (reverse << 1) | ((raw >> bit) & 1);
         raw = reverse;
      }
      state.endpoints[qbc_fields6[location]] |= raw << int(qbc_fields6[location + 1]);
   }
   state.endpoint_count = qbc_mode6[base + 2] != 0u ? 4 : 2;
   for (int endpoint = 1; endpoint < state.endpoint_count; ++endpoint) {
      if (qbc_mode6[base + 1] != 0u) {
         for (int channel = 0; channel < 3; ++channel) {
            int location = endpoint * 3 + channel;
            int delta_bits = int(qbc_mode6[base + 5 + channel]);
            state.endpoints[location] = (state.endpoints[channel] + quasar_bc_signed(state.endpoints[location], delta_bits)) & ((1 << endpoint_bits) - 1);
         }
      }
   }
   for (int i = 0; i < state.endpoint_count * 3; ++i) {
      int value = snorm ? quasar_bc_signed(state.endpoints[i], endpoint_bits) : state.endpoints[i];
      state.endpoints[i] = quasar_bc_unquantize(value, endpoint_bits, snorm);
   }
   state.part = quasar_bc_pull(words, state.cursor, int(qbc_mode6[base + 2]));
   state.valid = true;
   return state;
}

QBC_FN int
quasar_bc6_finish(int value, bool snorm)
{
   return snorm ? ((value < 0 ? -value : value) * 31 / 32) | (value < 0 ? 32768 : 0) : value * 31 / 64;
}

QBC_FN void
quasar_bc_bc6(QBC_WORDS(words), bool snorm, QBC_INOUT_RESULT(decoded))
{
   quasar_bc6_state state = quasar_bc6_prepare(words, snorm);
   for (int pixel = 0; pixel < 16; ++pixel) decoded[pixel * 4 + 3] = 15360;
   if (!state.valid) return;
   uint partitions = state.endpoint_count == 4 ? qbc_partition_two[state.part] : 0u;
   for (int pixel = 0; pixel < 16; ++pixel) {
      int index = quasar_bc_pull(words, state.cursor, state.index_bits - (quasar_bc_anchor(state.endpoint_count / 2, state.part, pixel) ? 1 : 0));
      int subset = int((partitions >> uint(pixel * 2)) & 3u);
      for (int channel = 0; channel < 3; ++channel) {
         int value = quasar_bc_mix(state.endpoints[subset * 6 + channel], state.endpoints[subset * 6 + 3 + channel], index, state.index_bits);
         decoded[pixel * 4 + channel] = quasar_bc6_finish(value, snorm);
      }
   }
}

QBC_FN void
quasar_bc6_pixel(QBC_WORDS(words), bool snorm, int pixel, QBC_RGB_RESULT(rgb))
{
   quasar_bc6_state state = quasar_bc6_prepare(words, snorm);
   for (int channel = 0; channel < 3; ++channel) rgb[channel] = 0;
   if (!state.valid) return;
   int anchors = pixel > 0 ? 1 : 0;
   if (state.endpoint_count == 4 && pixel > int(qbc_anchor_0[state.part])) ++anchors;
   int position = state.cursor + pixel * state.index_bits - anchors;
   int bits = state.index_bits - (quasar_bc_anchor(state.endpoint_count / 2, state.part, pixel) ? 1 : 0);
   int index = int(quasar_bc_field(words, position, bits));
   int subset = state.endpoint_count == 4 ? int((qbc_partition_two[state.part] >> uint(pixel * 2)) & 3u) : 0;
   for (int channel = 0; channel < 3; ++channel) {
      int value = quasar_bc_mix(state.endpoints[subset * 6 + channel], state.endpoints[subset * 6 + 3 + channel], index, state.index_bits);
      rgb[channel] = quasar_bc6_finish(value, snorm);
   }
}

QBC_FN void
quasar_bc_decode(QBC_WORDS(words), int format, QBC_RESULT(decoded))
{
   for (int i = 0; i < 64; ++i) decoded[i] = 0;
   if (format < 4) {
      for (int pixel = 0; pixel < 16; ++pixel) decoded[pixel * 4 + 3] = (format & 1) != 0 ? 127 * 35 : 255 * 35;
      quasar_bc_rgtc(words, 0, (format & 1) != 0, decoded);
      if (format >= 2) quasar_bc_rgtc(words, 1, (format & 1) != 0, decoded);
   } else if (format < 6) {
      quasar_bc_bc6(words, format == 5, decoded);
   } else {
      quasar_bc_bc7(words, decoded);
   }
}
#endif
