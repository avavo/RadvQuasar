// MIT License
// Copyright (c) 2026 Lee Gao

#ifndef BC_ASTC_PACK_H
#define BC_ASTC_PACK_H
#ifdef __cplusplus
#include <cstdint>
typedef uint32_t uint;
#define ASTC_REF(T, n) T &n
#define ASTC_ARRAY(T, n, s) const T (&n)[s]
#define ASTC_TABLE_BEGIN(n, s) static const uint n[s] = {
#define ASTC_TABLE_END }
static uint bitfieldReverse(uint v)
{
   v = ((v & 0x55555555u) << 1) | ((v >> 1) & 0x55555555u);
   v = ((v & 0x33333333u) << 2) | ((v >> 2) & 0x33333333u);
   v = ((v & 0x0f0f0f0fu) << 4) | ((v >> 4) & 0x0f0f0f0fu);
   v = ((v & 0x00ff00ffu) << 8) | ((v >> 8) & 0x00ff00ffu);
   return (v << 16) | (v >> 16);
}
#else
#define ASTC_REF(T, n) inout T n
#define ASTC_ARRAY(T, n, s) T n[s]
#define ASTC_TABLE_BEGIN(n, s) const uint n[s] = uint[s](
#define ASTC_TABLE_END )
#endif

struct AstcBlock { uint word[4]; };

ASTC_TABLE_BEGIN(astc_trits, 243)
   0,1,2,4,5,6,8,9,10,16,17,18,20,21,22,24,25,26,3,7,15,19,23,27,12,13,14,
   32,33,34,36,37,38,40,41,42,48,49,50,52,53,54,56,57,58,35,39,47,51,55,59,44,45,46,
   64,65,66,68,69,70,72,73,74,80,81,82,84,85,86,88,89,90,67,71,79,83,87,91,76,77,78,
   128,129,130,132,133,134,136,137,138,144,145,146,148,149,150,152,153,154,
   131,135,143,147,151,155,140,141,142,160,161,162,164,165,166,168,169,170,
   176,177,178,180,181,182,184,185,186,163,167,175,179,183,187,172,173,174,
   192,193,194,196,197,198,200,201,202,208,209,210,212,213,214,216,217,218,
   195,199,207,211,215,219,204,205,206,96,97,98,100,101,102,104,105,106,
   112,113,114,116,117,118,120,121,122,99,103,111,115,119,123,108,109,110,
   224,225,226,228,229,230,232,233,234,240,241,242,244,245,246,248,249,250,
   227,231,239,243,247,251,236,237,238,28,29,30,60,61,62,92,93,94,
   156,157,158,188,189,190,220,221,222,31,63,127,159,191,255,252,253,254
ASTC_TABLE_END;

ASTC_TABLE_BEGIN(astc_unscramble, 240)
   0,16,32,2,18,34,4,20,36,6,22,38,8,24,40,10,26,42,12,28,44,14,30,46,
   47,31,15,45,29,13,43,27,11,41,25,9,39,23,7,37,21,5,35,19,3,33,17,1,
   0,64,128,2,66,130,4,68,132,6,70,134,8,72,136,10,74,138,12,76,140,
   14,78,142,16,80,144,18,82,146,20,84,148,22,86,150,24,88,152,26,90,154,
   28,92,156,30,94,158,32,96,160,34,98,162,36,100,164,38,102,166,40,104,168,
   42,106,170,44,108,172,46,110,174,48,112,176,50,114,178,52,116,180,54,118,182,
   56,120,184,58,122,186,60,124,188,62,126,190,191,127,63,189,125,61,187,123,59,
   185,121,57,183,119,55,181,117,53,179,115,51,177,113,49,175,111,47,173,109,45,
   171,107,43,169,105,41,167,103,39,165,101,37,163,99,35,161,97,33,159,95,31,
   157,93,29,155,91,27,153,89,25,151,87,23,149,85,21,147,83,19,145,81,17,
   143,79,15,141,77,13,139,75,11,137,73,9,135,71,7,133,69,5,131,67,3,129,65,1
ASTC_TABLE_END;

void astc_write(ASTC_REF(AstcBlock, block), uint offset, uint value, uint bits)
{
   uint word = offset >> 5;
   uint shift = offset & 31u;
   uint mask = (1u << bits) - 1u;
   value &= mask;
   if (word < 4u)
      block.word[word] |= value << shift;
   if (shift + bits > 32u && word + 1u < 4u)
      block.word[word + 1u] |= value >> (32u - shift);
}

void astc_write_endpoints(ASTC_REF(AstcBlock, block), ASTC_ARRAY(uint, ep, 8), uint count, bool alpha)
{
   uint quantized[8];
   uint maximum = alpha ? 47u : 191u;
   uint scale = ((maximum << 16u) + 127u) / 255u;
   for (uint i = 0u; i < 8u; i++)
      quantized[i] = i < count ? astc_unscramble[((ep[i] * scale + 32768u) >> 16u) + (alpha ? 0u : 48u)] : 0u;
   uint offset = 17u;
   uint bits = alpha ? 4u : 6u;
   for (uint i = 0u; i < count; i += 5u) {
      uint group[5];
      for (uint j = 0u; j < 5u; j++)
         group[j] = i + j < count ? quantized[i + j] : 0u;
      uint index = (group[0] >> bits) + 3u * (group[1] >> bits) +
                   9u * (group[2] >> bits) + 27u * (group[3] >> bits) + 81u * (group[4] >> bits);
      uint packed = astc_trits[index];
      for (uint j = 0u; j < 5u && i + j < count; j++) {
         astc_write(block, offset, group[j], bits);
         offset += bits;
         uint n = j == 2u || j == 4u ? 1u : 2u;
         uint position = j == 0u ? 0u : j == 1u ? 2u : j == 2u ? 4u : j == 3u ? 5u : 7u;
         astc_write(block, offset, packed >> position, n);
         offset += n;
      }
   }
}

ASTC_TABLE_BEGIN(astc_endpoint_48, 48)
   0,5,11,16,21,27,32,38,43,48,54,59,65,70,76,81,86,92,97,103,108,113,119,124,
   131,136,142,147,152,158,163,169,174,179,185,190,196,201,207,212,217,223,228,234,239,244,250,255
ASTC_TABLE_END;

uint astc_endpoint_value(uint value, bool alpha)
{
   uint maximum = alpha ? 47u : 191u;
   uint scale = ((maximum << 16u) + 127u) / 255u;
   uint q = (value * scale + 32768u) >> 16u;
   if (alpha) return astc_endpoint_48[q];
   return q < 96u ? 4u * (q / 3u) + q % 3u : 129u + 4u * ((q - 96u) / 3u) + (q - 96u) % 3u;
}

AstcBlock astc_pack_rgba_plane(ASTC_ARRAY(uint, ep, 8), ASTC_ARRAY(uint, weights, 32), bool alpha, bool dual, uint component)
{
   AstcBlock block;
   for (uint i = 0u; i < 4u; i++) block.word[i] = 0u;
   block.word[0] = (dual ? 0x442u : 0x242u) | ((alpha ? 12u : 8u) << 13u);
   uint sum0 = 0u, sum1 = 0u, ordered[8];
   for (uint c = 0u; c < 3u; c++) {
      sum0 += astc_endpoint_value(ep[2u*c], alpha);
      sum1 += astc_endpoint_value(ep[2u*c+1u], alpha);
   }
   bool reverse = sum0 > sum1;
   for (uint i = 0u; i < 8u; i++) ordered[i] = ep[i ^ (reverse ? 1u : 0u)];
   astc_write_endpoints(block, ordered, alpha ? 8u : 6u, alpha);
   if (dual) astc_write(block, 62u, component, 2u);
   uint bits = dual ? 2u : 4u;
   for (uint i = 0u; i < (dual ? 32u : 16u); i++) {
      uint weight = reverse ? 255u - weights[i] : weights[i];
      uint q = (weight * (dual ? 771u : 3855u) + 32768u) >> 16u;
      astc_write(block, 128u - bits * (i + 1u), bitfieldReverse(q) >> (32u - bits), bits);
   }
   return block;
}

AstcBlock astc_pack_rgba_mode(ASTC_ARRAY(uint, ep, 8), ASTC_ARRAY(uint, weights, 32), bool alpha, bool dual)
{
   return astc_pack_rgba_plane(ep, weights, alpha, dual, 3u);
}

AstcBlock astc_pack_rgba(ASTC_ARRAY(uint, ep, 8), ASTC_ARRAY(uint, weights, 32), bool alpha)
{
   return astc_pack_rgba_mode(ep, weights, alpha, alpha);
}

AstcBlock astc_pack_rgtc(ASTC_ARRAY(uint, ep, 8), ASTC_ARRAY(uint, weights, 32), bool dual)
{
   AstcBlock block;
   for (uint i = 0u; i < 4u; i++) block.word[i] = 0u;
   block.word[0] = dual ? (0x442u | (4u << 13u)) : 0x242u;
   uint count = dual ? 4u : 2u;
   for (uint i = 0u; i < count; i++) astc_write(block, 17u + i * 8u, ep[i], 8u);
   if (dual) astc_write(block, 62u, 3u, 2u);
   uint weight_bits = dual ? 2u : 4u;
   uint scale = dual ? 771u : 3855u;
   for (uint i = 0u; i < (dual ? 32u : 16u); i++) {
      uint q = (weights[i] * scale + 32768u) >> 16u;
      astc_write(block, 128u - weight_bits * (i + 1u), bitfieldReverse(q) >> (32u - weight_bits), weight_bits);
   }
   return block;
}

AstcBlock astc_encode_ldr_box(ASTC_ARRAY(uint, pixels, 64), uint channels)
{
   uint lo[4], hi[4], ep[8], weights[32];
   for (uint c = 0u; c < 4u; c++) { lo[c] = 255u; hi[c] = 0u; }
   for (uint i = 0u; i < 16u; i++) {
      for (uint c = 0u; c < 4u; c++) {
         uint v = pixels[4u * i + c];
         lo[c] = v < lo[c] ? v : lo[c];
         hi[c] = v > hi[c] ? v : hi[c];
      }
   }
   for (uint c = 0u; c < 4u; c++) { ep[2u*c] = lo[c]; ep[2u*c+1u] = hi[c]; }
   for (uint i = 0u; i < 32u; i++) weights[i] = 0u;
   if (channels == 1u || channels == 2u) {
      bool dual = channels == 2u;
      for (uint i = 0u; i < 16u; i++) {
         uint range_r = hi[0] - lo[0], range_g = hi[1] - lo[1];
         uint red = range_r == 0u ? 0u : ((pixels[4u*i] - lo[0]) * 255u + range_r / 2u) / range_r;
         uint green = range_g == 0u ? 0u : ((pixels[4u*i+1u] - lo[1]) * 255u + range_g / 2u) / range_g;
         weights[dual ? 2u*i : i] = red;
         if (dual) weights[2u*i+1u] = green;
      }
      return astc_pack_rgtc(ep, weights, dual);
   }
   bool alpha = lo[3] < 255u;
   uint length_squared = 0u;
   for (uint c = 0u; c < 3u; c++) { uint d = hi[c] - lo[c]; length_squared += d*d; }
   for (uint i = 0u; i < 16u; i++) {
      uint projection = 0u;
      for (uint c = 0u; c < 3u; c++) projection += (pixels[4u*i+c] - lo[c]) * (hi[c] - lo[c]);
      uint color = length_squared == 0u ? 0u : (projection * 255u + length_squared / 2u) / length_squared;
      weights[alpha ? 2u*i : i] = color;
      if (alpha) {
         uint range = hi[3] - lo[3];
         weights[2u*i+1u] = range == 0u ? 0u : ((pixels[4u*i+3u] - lo[3]) * 255u + range / 2u) / range;
      }
   }
   return astc_pack_rgba(ep, weights, alpha);
}

uint astc_weight_value(uint weight, bool dual)
{
   uint q = (weight * (dual ? 771u : 3855u) + 32768u) >> 16u;
   if (dual) return q == 0u ? 0u : q == 1u ? 21u : q == 2u ? 43u : 64u;
   return q < 4u ? q * 4u : q < 8u ? q * 4u + 1u : q < 12u ? q * 4u + 3u : q * 4u + 4u;
}

uint astc_fit_plane_error(ASTC_ARRAY(uint, pixels, 64), ASTC_ARRAY(uint, ep, 8),
                         ASTC_ARRAY(uint, weights, 32), bool alpha, bool dual, uint component)
{
   uint error = 0u;
   for (uint i = 0u; i < 16u; i++) {
      for (uint c = 0u; c < 4u; c++) {
         uint w = astc_weight_value(weights[dual ? 2u*i + (c == component ? 1u : 0u) : i], dual);
         uint value = (astc_endpoint_value(ep[2u*c], alpha) * (64u-w) +
                       astc_endpoint_value(ep[2u*c+1u], alpha) * w + 32u) >> 6u;
         int delta = int(value) - int(pixels[4u*i+c]);
         error += uint(delta * delta) * (c == 3u ? 8u : 1u);
         if (c == 3u && (((pixels[4u*i+c] == 0u || pixels[4u*i+c] == 255u) && delta != 0) ||
                         ((value >= 128u) != (pixels[4u*i+c] >= 128u))))
            error += 1048576u;
      }
   }
   return error;
}

uint astc_fit_error(ASTC_ARRAY(uint, pixels, 64), ASTC_ARRAY(uint, ep, 8),
                    ASTC_ARRAY(uint, weights, 32), bool alpha, bool dual)
{
   return astc_fit_plane_error(pixels, ep, weights, alpha, dual, 3u);
}

ASTC_TABLE_BEGIN(astc_quints, 125)
   0,1,2,3,4,8,9,10,11,12,16,17,18,19,20,24,25,26,27,28,5,13,21,29,6,
   32,33,34,35,36,40,41,42,43,44,48,49,50,51,52,56,57,58,59,60,37,45,53,61,14,
   64,65,66,67,68,72,73,74,75,76,80,81,82,83,84,88,89,90,91,92,69,77,85,93,22,
   96,97,98,99,100,104,105,106,107,108,112,113,114,115,116,120,121,122,123,124,101,109,117,125,30,
   102,103,70,71,38,110,111,78,79,46,118,119,86,87,54,126,127,94,95,62,39,47,55,63,7
ASTC_TABLE_END;

AstcBlock astc_pack_rg5(ASTC_ARRAY(uint, ep, 8), ASTC_ARRAY(uint, weights, 32))
{
   AstcBlock block, packed;
   for (uint i = 0u; i < 4u; i++) { block.word[i] = 0u; packed.word[i] = 0u; }
   block.word[0] = 0x452u | (4u << 13u);
   for (uint i = 0u; i < 4u; i++) astc_write(block, 17u + i*8u, ep[i], 8u);
   astc_write(block, 51u, 3u, 2u);
   for (uint i = 0u; i < 32u; i += 3u) {
      uint index = weights[i] + 5u*weights[i+1u];
      if (i + 2u < 32u) index += 25u*weights[i+2u];
      astc_write(packed, (i/3u)*7u, astc_quints[index], i + 2u < 32u ? 7u : 5u);
   }
   for (uint i = 0u; i < 3u; i++) block.word[3u-i] |= bitfieldReverse(packed.word[i]);
   return block;
}

AstcBlock astc_encode_rg(ASTC_ARRAY(uint, pixels, 64))
{
   uint ep[8], weights[32], best_ep[8], best_weights[32];
   uint old_error = 0u, best_error = 0u;
   for (uint i = 0u; i < 8u; i++) { ep[i] = 0u; best_ep[i] = 0u; }
   for (uint c = 0u; c < 2u; c++) {
      uint lo = 255u, hi = 0u;
      for (uint i = 0u; i < 16u; i++) {
         uint value = pixels[4u*i+c];
         lo = value < lo ? value : lo;
         hi = value > hi ? value : hi;
      }
      ep[2u*c] = lo; ep[2u*c+1u] = hi;
      uint range = hi-lo;
      for (uint i = 0u; i < 16u; i++) {
         uint weight = range == 0u ? 0u : ((pixels[4u*i+c]-lo)*255u+range/2u)/range;
         uint w = astc_weight_value(weight, true);
         int delta = int((lo*(64u-w)+hi*w+32u)>>6u) - int(pixels[4u*i+c]);
         old_error += uint(delta*delta);
      }
      uint channel_error = 0xffffffffu;
      for (uint pass = 0u; pass < 4u; pass++) {
         uint error = 0u;
         int aa = 0, ab = 0, cc = 0, d = 0, e = 0;
         for (uint i = 0u; i < 16u; i++) {
            uint best_q = 0u, minimum = 0xffffffffu;
            for (uint q = 0u; q < 5u; q++) {
               int delta = int((ep[2u*c]*(4u-q)+ep[2u*c+1u]*q+2u)>>2u) - int(pixels[4u*i+c]);
               uint squared = uint(delta*delta);
               if (squared < minimum) { minimum = squared; best_q = q; }
            }
            weights[2u*i+c] = best_q;
            error += minimum;
            int q = int(best_q), u = 4-q, v = int(pixels[4u*i+c]);
            aa += u*u; ab += u*q; cc += q*q; d += v*u; e += v*q;
         }
         if (error < channel_error) {
            channel_error = error;
            best_ep[2u*c] = ep[2u*c]; best_ep[2u*c+1u] = ep[2u*c+1u];
            for (uint i = 0u; i < 16u; i++) best_weights[2u*i+c] = weights[2u*i+c];
         }
         int det = aa*cc-ab*ab;
         if (det > 0) {
            int left = (4*(d*cc-e*ab)+det/2)/det;
            int right = (4*(e*aa-d*ab)+det/2)/det;
            ep[2u*c] = uint(left < 0 ? 0 : left > 255 ? 255 : left);
            ep[2u*c+1u] = uint(right < 0 ? 0 : right > 255 ? 255 : right);
         }
      }
      best_error += channel_error;
   }
   return best_error < old_error ? astc_pack_rg5(best_ep, best_weights) : astc_encode_ldr_box(pixels, 2u);
}

AstcBlock astc_encode_ldr_scored(ASTC_ARRAY(uint, pixels, 64), uint channels, uint plane_mask, ASTC_REF(uint, score))
{
   score = 0u;
   if (channels == 2u) return astc_encode_rg(pixels);
   if (channels < 3u) return astc_encode_ldr_box(pixels, channels);
   uint lo[4], hi[4], best_ep[8], best_weights[32];
   for (uint c = 0u; c < 4u; c++) { lo[c] = 255u; hi[c] = 0u; }
   for (uint i = 0u; i < 16u; i++)
      for (uint c = 0u; c < 4u; c++) {
         uint value = pixels[4u*i+c];
         lo[c] = value < lo[c] ? value : lo[c];
         hi[c] = value > hi[c] ? value : hi[c];
      }
   bool alpha = lo[3] < 255u;
   bool best_dual = alpha;
   for (uint c = 0u; c < 4u; c++) { best_ep[2u*c] = lo[c]; best_ep[2u*c+1u] = hi[c]; }
   uint length_squared = 0u;
   for (uint c = 0u; c < 3u; c++) { uint d = hi[c] - lo[c]; length_squared += d*d; }
   for (uint i = 0u; i < 32u; i++) best_weights[i] = 0u;
   for (uint i = 0u; i < 16u; i++) {
      uint projection = 0u;
      for (uint c = 0u; c < 3u; c++) projection += (pixels[4u*i+c] - lo[c]) * (hi[c] - lo[c]);
      best_weights[alpha ? 2u*i : i] = length_squared == 0u ? 0u : (projection * 255u + length_squared/2u) / length_squared;
      if (alpha) {
         uint range = hi[3] - lo[3];
         best_weights[2u*i+1u] = range == 0u ? 0u : ((pixels[4u*i+3u] - lo[3]) * 255u + range/2u) / range;
      }
   }
   uint best_error = astc_fit_error(pixels, best_ep, best_weights, alpha, best_dual);
   for (uint mode = 0u; mode < (alpha ? 2u : 1u); mode++) {
      bool dual = alpha && mode == 0u;
      uint dimensions = mode == 1u ? 4u : 3u;
      uint first = 0u, second = 0u;
      for (uint pass = 0u; pass < 3u; pass++) {
         uint farthest = 0u, distance = 0u;
         for (uint i = 0u; i < 16u; i++) {
            uint squared = 0u;
            for (uint c = 0u; c < dimensions; c++) {
               int delta = int(pixels[4u*i+c]) - int(pixels[4u*first+c]);
               squared += uint(delta*delta) * (c == 3u ? 8u : 1u);
            }
            if (squared > distance) { distance = squared; farthest = i; }
         }
         second = first;
         first = farthest;
      }
      uint ep[8], weights[32];
      uint sum_first = 0u, sum_second = 0u;
      for (uint c = 0u; c < 3u; c++) { sum_first += pixels[4u*first+c]; sum_second += pixels[4u*second+c]; }
      if (sum_first > sum_second) { uint temporary = first; first = second; second = temporary; }
      for (uint c = 0u; c < 4u; c++) {
         ep[2u*c] = c == 3u && dual ? lo[c] : pixels[4u*first+c];
         ep[2u*c+1u] = c == 3u && dual ? hi[c] : pixels[4u*second+c];
      }
      int length = 0;
      for (uint c = 0u; c < dimensions; c++) {
         int d = int(ep[2u*c+1u]) - int(ep[2u*c]);
         length += d*d * (c == 3u ? 8 : 1);
      }
      for (uint i = 0u; i < 32u; i++) weights[i] = 0u;
      for (uint i = 0u; i < 16u; i++) {
         int projection = 0;
         for (uint c = 0u; c < dimensions; c++)
            projection += (int(pixels[4u*i+c]) - int(ep[2u*c])) *
                          (int(ep[2u*c+1u]) - int(ep[2u*c])) * (c == 3u ? 8 : 1);
         int value = length == 0 ? 0 : (projection * 255 + length/2) / length;
         weights[dual ? 2u*i : i] = uint(value < 0 ? 0 : value > 255 ? 255 : value);
         if (dual) {
            uint range = hi[3] - lo[3];
            weights[2u*i+1u] = range == 0u ? 0u : ((pixels[4u*i+3u] - lo[3]) * 255u + range/2u) / range;
         }
      }
      uint error = astc_fit_error(pixels, ep, weights, alpha, dual);
      if (error < best_error) {
         best_error = error;
         best_dual = dual;
         for (uint i = 0u; i < 8u; i++) best_ep[i] = ep[i];
         for (uint i = 0u; i < 32u; i++) best_weights[i] = weights[i];
      }
   }
   uint best_component = 3u;
   bool best_alpha = alpha;
   if (best_error > 1024u) {
      for (uint component = 0u; component < 3u; component++) {
         if ((plane_mask & (1u << component)) == 0u) continue;
         if (hi[component] - lo[component] < 8u) continue;
         uint first = 0u, second = 0u;
         for (uint pass = 0u; pass < 3u; pass++) {
            uint farthest = 0u, distance = 0u;
            for (uint i = 0u; i < 16u; i++) {
               uint squared = 0u;
               for (uint c = 0u; c < 4u; c++) {
                  if (c == component) continue;
                  int delta = int(pixels[4u*i+c]) - int(pixels[4u*first+c]);
                  squared += uint(delta*delta) * (c == 3u ? 8u : 1u);
               }
               if (squared > distance) { distance = squared; farthest = i; }
            }
            second = first;
            first = farthest;
         }
         uint ep[8], weights[32];
         int length = 0;
         for (uint c = 0u; c < 4u; c++) {
            ep[2u*c] = c == component ? lo[c] : pixels[4u*first+c];
            ep[2u*c+1u] = c == component ? hi[c] : pixels[4u*second+c];
            if (c != component) {
               int delta = int(ep[2u*c+1u]) - int(ep[2u*c]);
               length += delta*delta * (c == 3u ? 8 : 1);
            }
         }
         uint range = hi[component] - lo[component];
         for (uint i = 0u; i < 16u; i++) {
            int projection = 0;
            for (uint c = 0u; c < 4u; c++) {
               if (c == component) continue;
               projection += (int(pixels[4u*i+c]) - int(ep[2u*c])) *
                             (int(ep[2u*c+1u]) - int(ep[2u*c])) * (c == 3u ? 8 : 1);
            }
            int value = length == 0 ? 0 : (projection*255 + length/2)/length;
            weights[2u*i] = uint(value < 0 ? 0 : value > 255 ? 255 : value);
            weights[2u*i+1u] = ((pixels[4u*i+component]-lo[component])*255u+range/2u)/range;
         }
         uint error = astc_fit_plane_error(pixels, ep, weights, true, true, component);
         if (error < best_error) {
            best_error = error;
            best_component = component;
            best_alpha = true;
            best_dual = true;
            for (uint i = 0u; i < 8u; i++) best_ep[i] = ep[i];
            for (uint i = 0u; i < 32u; i++) best_weights[i] = weights[i];
         }
      }
   }
   score = best_error;
   return astc_pack_rgba_plane(best_ep, best_weights, best_alpha, best_dual, best_component);
}

AstcBlock astc_encode_ldr(ASTC_ARRAY(uint, pixels, 64), uint channels)
{
   uint score;
   return astc_encode_ldr_scored(pixels, channels, 7u, score);
}

ASTC_TABLE_BEGIN(astc_bc7_partitions, 128)
   0x0333301cu,0x00ccdc44u,0x02222014u,0x01ddcc42u,0x00444410u,0x03bb999cu,0x03b3201du,0x0044dc05u,
   0x00ddfc5bu,0x009dfc6fu,0x03fbb009u,0x0004cc3du,0x0004dc6bu,0x0044dc05u,0x004dfc48u,0x000dfc45u,
   0x03200095u,0x01dffc1eu,0x00004cccu,0x03fbb009u,0x03fa0032u,0x000dfc45u,0x005ffc72u,0x03200095u,
   0x00005df0u,0x00001cabu,0x0003fc11u,0x0003dccfu,0x03ffc04eu,0x00403c59u,0x003ffc27u,0x007ffdbbu,
   0x0003bfe1u,0x0003fc11u,0x03fdc4fcu,0x0002309cu,0x023bff3cu,0x033bfcd2u,0x0023382bu,0x00033a51u,
   0x0002309cu,0x03fdc4fcu,0x01cc4074u,0x0033fcc6u,0x033bfcd2u,0x03bbfcf9u,0x01ccc5dcu,0x0233b849u,
   0x00223111u,0x01ddcc42u,0x033bbeacu,0x033bfcd2u,0x01999967u,0x01199863u,0x03364c9fu,0x0324cc0eu,
   0x03a04c31u,0x03a07f1eu,0x03c03cf6u,0x03803c7cu,0x01c23925u,0x03c03a25u,0x03bb8d94u,0x03112e0bu,
   0x015554c3u,0x0155741bu,0x003c3eb6u,0x001c3c1au,0x03b607c6u,0x01d92097u,0x0324cc0eu,0x03204c8eu,
   0x030fc7aau,0x000f07e6u,0x02891623u,0x028ddcf5u,0x005e39f4u,0x03aff436u,0x036edec9u,0x01c8b74fu,
   0x02204555u,0x01cf9bf7u,0x004d20aeu,0x004b004bu,0x03364c9fu,0x0324cc0eu,0x00fff2dau,0x02000c38u,
   0x01224b2bu,0x007fa4f7u,0x00f00d2eu,0x00fa0da6u,0x019226d7u,0x019b3403u,0x00090090u,0x03fe7fd7u,
   0x0001c146u,0x0008894fu,0x0003b04cu,0x00038092u,0x003b01a2u,0x013301feu,0x03777e8fu,0x0004804au,
   0x00db260cu,0x00dbb523u,0x020db3beu,0x004db3dcu,0x0313e6d4u,0x01e33b05u,0x01cc4074u,0x02602cafu,
   0x03b325d7u,0x01bb270cu,0x0273b873u,0x01ccc5dcu,0x01fb0417u,0x0005f862u,0x0003dccfu,0x03dc7960u,
   0x00c43e42u,0x03b3e0acu,0x003f23c4u,0x023fb0c2u,0x02222c19u,0x02224c6du,0x0047f4e7u,0x03bc8901u
ASTC_TABLE_END;

AstcBlock astc_encode_two_partitions(ASTC_ARRAY(uint, pixels, 64), uint pattern, ASTC_REF(uint, score))
{
   uint mask = pattern >> 10u;
   uint endpoints[16], weights[16];
   for (uint part = 0u; part < 2u; part++) {
      uint first = 0u, second = 0u;
      for (uint i = 0u; i < 16u; i++) {
         if (((mask >> i) & 1u) == part) { first = i; break; }
      }
      for (uint pass = 0u; pass < 3u; pass++) {
         uint farthest = first, distance = 0u;
         for (uint i = 0u; i < 16u; i++) {
            if (((mask >> i) & 1u) != part) continue;
            uint squared = 0u;
            for (uint c = 0u; c < 4u; c++) {
               int delta = int(pixels[4u*i+c])-int(pixels[4u*first+c]);
               squared += uint(delta*delta) * (c == 3u ? 8u : 1u);
            }
            if (squared > distance) { distance = squared; farthest = i; }
         }
         second = first;
         first = farthest;
      }
      uint sum0 = 0u, sum1 = 0u;
      for (uint c = 0u; c < 4u; c++) {
         endpoints[8u*part+2u*c] = (pixels[4u*first+c]*15u+127u)/255u;
         endpoints[8u*part+2u*c+1u] = (pixels[4u*second+c]*15u+127u)/255u;
         if (c < 3u) {
            sum0 += endpoints[8u*part+2u*c];
            sum1 += endpoints[8u*part+2u*c+1u];
         }
      }
      if (sum0 > sum1) {
         for (uint c = 0u; c < 4u; c++) {
            uint value = endpoints[8u*part+2u*c];
            endpoints[8u*part+2u*c] = endpoints[8u*part+2u*c+1u];
            endpoints[8u*part+2u*c+1u] = value;
         }
      }
   }
   score = 0u;
   for (uint i = 0u; i < 16u; i++) {
      uint part = (mask >> i) & 1u;
      uint best = 0u, best_error = 0xffffffffu;
      for (uint q = 0u; q < 4u; q++) {
         uint weight = q == 0u ? 0u : q == 1u ? 21u : q == 2u ? 43u : 64u;
         uint error = 0u;
         for (uint c = 0u; c < 4u; c++) {
            uint value = (17u*endpoints[8u*part+2u*c]*(64u-weight)+
                          17u*endpoints[8u*part+2u*c+1u]*weight+32u)>>6u;
            int delta = int(value)-int(pixels[4u*i+c]);
            error += uint(delta*delta) * (c == 3u ? 8u : 1u);
            if (c == 3u && (((pixels[4u*i+c] == 0u || pixels[4u*i+c] == 255u) && delta != 0) ||
                            ((value >= 128u) != (pixels[4u*i+c] >= 128u)))) error += 1048576u;
         }
         if (error < best_error) { best = q; best_error = error; }
      }
      weights[i] = best;
      score += best_error;
   }
   AstcBlock block;
   for (uint i = 0u; i < 4u; i++) block.word[i] = 0u;
   block.word[0] = 0x42u | (1u<<11u) | ((pattern&1023u)<<13u) | (48u<<23u);
   for (uint i = 0u; i < 16u; i++) {
      astc_write(block, 29u+4u*i, endpoints[i], 4u);
      astc_write(block, 126u-2u*i, bitfieldReverse(weights[i])>>30u, 2u);
   }
   return block;
}

AstcBlock astc_encode_bc7(ASTC_ARRAY(uint, pixels, 64), uint source)
{
   uint plane_mask = (source & 1u) != 0u || (source & 7u) == 4u ? 7u : 0u;
   uint rotation = 0u;
   if ((source & 31u) == 16u) rotation = (source >> 5u) & 3u;
   else if ((source & 63u) == 32u) rotation = (source >> 6u) & 3u;
   if (rotation != 0u) plane_mask = 1u << (rotation - 1u);
   uint score;
   AstcBlock best = astc_encode_ldr_scored(pixels, 4u, plane_mask, score);
   uint pattern_index = 64u;
   if ((source&255u) == 128u) pattern_index = (source>>8u)&63u;
   else if ((source&15u) == 8u) pattern_index = (source>>4u)&63u;
   else if ((source&3u) == 2u) pattern_index = (source>>2u)&63u;
   if (pattern_index < 64u && score > 1024u) {
      for (uint i = 0u; i < 2u; i++) {
         uint error;
         AstcBlock candidate = astc_encode_two_partitions(pixels, astc_bc7_partitions[2u*pattern_index+i], error);
         if (error < score) { best = candidate; score = error; }
      }
   }
   return best;
}

#undef ASTC_REF
#undef ASTC_ARRAY
#undef ASTC_TABLE_BEGIN
#undef ASTC_TABLE_END
#endif
