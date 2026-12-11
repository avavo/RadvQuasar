/* SPDX-License-Identifier: MIT */

/* Integer arithmetic used when the Xclipse shader core cannot execute FP64. */
const uint64_t qfp_sign = 0x8000000000000000ul;
const uint64_t qfp_inf = 0x7ff0000000000000ul;
const uint64_t qfp_quiet_nan = 0x7ff8000000000000ul;
const uint64_t qfp_hidden = uint64_t(1) << 52;

struct qfp_uint128 {
   uint64_t lo;
   uint64_t hi;
};

int qfp_msb(uint64_t x)
{
   uint high = uint(x >> 32);
   return high != 0u ? 32 + findMSB(high) : findMSB(uint(x));
}

int qfp_top(qfp_uint128 x)
{
   return x.hi != 0ul ? 64 + qfp_msb(x.hi) : qfp_msb(x.lo);
}

qfp_uint128 qfp_left(qfp_uint128 x, int n)
{
   if (n == 0)
      return x;
   if (n < 64)
      return qfp_uint128(x.lo << n, (x.hi << n) | (x.lo >> (64 - n)));
   return qfp_uint128(0ul, x.lo << (n - 64));
}

qfp_uint128 qfp_right_sticky(qfp_uint128 x, int n)
{
   if (n <= 0)
      return qfp_left(x, -n);
   if (n < 64) {
      uint64_t lost = x.lo << (64 - n);
      return qfp_uint128((x.lo >> n) | (x.hi << (64 - n)) | uint64_t(lost != 0ul), x.hi >> n);
   }
   if (n == 64)
      return qfp_uint128(x.hi | uint64_t(x.lo != 0ul), 0ul);
   if (n < 128) {
      uint64_t lost = x.lo | (x.hi << (128 - n));
      return qfp_uint128((x.hi >> (n - 64)) | uint64_t(lost != 0ul), 0ul);
   }
   return qfp_uint128(uint64_t((x.lo | x.hi) != 0ul), 0ul);
}

uint64_t qfp_pack(uint64_t sign, qfp_uint128 magnitude, int unit_exp)
{
   int top = qfp_top(magnitude);
   if (top < 0)
      return sign;

   int exponent = unit_exp + top;
   if (exponent > 1023)
      return sign | qfp_inf;

   /* Keep three bits for rounding. Subnormal numbers have a fixed ulp of 2^-1074. */
   int discarded_bits = top - 52 + max(-1022 - exponent, 0);
   uint64_t round_bits = qfp_right_sticky(magnitude, discarded_bits - 3).lo;
   uint64_t mantissa = round_bits >> 3;
   uint64_t rest = round_bits & 7ul;
   mantissa += uint64_t(rest > 4ul || (rest == 4ul && (mantissa & 1ul) != 0ul));
   if (exponent < -1022)
      return sign | mantissa;
   if (mantissa >= (qfp_hidden << 1)) {
      mantissa >>= 1;
      exponent++;
   }
   return sign | (uint64_t(exponent + 1023) << 52) | (mantissa & (qfp_hidden - 1ul));
}

struct qfp_finite {
   uint64_t mantissa;
   int exponent;
};

qfp_finite qfp_normalize(uint64_t magnitude)
{
   int encoded = int(magnitude >> 52);
   uint64_t fraction = magnitude & (qfp_hidden - 1ul);
   if (encoded != 0)
      return qfp_finite(fraction | qfp_hidden, encoded - 1023);
   int shift = 52 - qfp_msb(fraction);
   return qfp_finite(fraction << shift, -1022 - shift);
}

uint64_t quasar_fdiv64(uint64_t a, uint64_t b)
{
   uint64_t sign = (a ^ b) & qfp_sign;
   a &= ~qfp_sign;
   b &= ~qfp_sign;
   if (a > qfp_inf || b > qfp_inf || (a == qfp_inf && b == qfp_inf) || (a == 0ul && b == 0ul))
      return qfp_quiet_nan;
   if (a == qfp_inf || b == 0ul)
      return sign | qfp_inf;
   if (a == 0ul || b == qfp_inf)
      return sign;

   qfp_finite num = qfp_normalize(a);
   qfp_finite den = qfp_normalize(b);
   int exponent = num.exponent - den.exponent;
   uint64_t remainder = num.mantissa;
   if (remainder < den.mantissa) {
      remainder <<= 1;
      exponent--;
   }

   /* Restoring division with 53 significant bits and three rounding bits. */
   uint64_t quotient = 0ul;
   for (int i = 0; i < 56; i++) {
      bool bit = remainder >= den.mantissa;
      quotient = (quotient << 1) | uint64_t(bit);
      if (bit)
         remainder -= den.mantissa;
      remainder <<= 1;
   }
   return qfp_pack(sign, qfp_uint128(quotient | uint64_t(remainder != 0ul), 0ul), exponent - 55);
}

qfp_uint128 qfp_multiply(uint64_t a, uint64_t b)
{
   uint64_t lo_lo = uint64_t(uint(a)) * uint64_t(uint(b));
   uint64_t hi_lo = (a >> 32) * uint64_t(uint(b));
   uint64_t lo_hi = uint64_t(uint(a)) * (b >> 32);
   uint64_t middle = (lo_lo >> 32) + uint64_t(uint(hi_lo)) + uint64_t(uint(lo_hi));
   return qfp_uint128((middle << 32) | uint64_t(uint(lo_lo)),
                       (a >> 32) * (b >> 32) + (hi_lo >> 32) + (lo_hi >> 32) + (middle >> 32));
}

uint64_t quasar_ffma64(uint64_t a, uint64_t b, uint64_t c)
{
   uint64_t product_sign = (a ^ b) & qfp_sign;
   uint64_t addend_sign = c & qfp_sign;
   a &= ~qfp_sign;
   b &= ~qfp_sign;
   c &= ~qfp_sign;
   if (a > qfp_inf || b > qfp_inf || c > qfp_inf)
      return qfp_quiet_nan;
   if (a == qfp_inf || b == qfp_inf) {
      if (a == 0ul || b == 0ul || (c == qfp_inf && product_sign != addend_sign))
         return qfp_quiet_nan;
      return product_sign | qfp_inf;
   }
   if (a == 0ul || b == 0ul) {
      if (c == 0ul)
         return product_sign & addend_sign;
      return addend_sign | c;
   }
   if (c == qfp_inf)
      return addend_sign | c;

   qfp_finite lhs = qfp_normalize(a);
   qfp_finite rhs = qfp_normalize(b);
   qfp_uint128 product = qfp_multiply(lhs.mantissa, rhs.mantissa);
   int product_unit = lhs.exponent + rhs.exponent - 104;
   if (c == 0ul)
      return qfp_pack(product_sign, product, product_unit);

   /* Place the leading bits at 116 before alignment. This keeps the product exact
    * for cancellation and leaves headroom for the sum.
    */
   qfp_finite addend = qfp_normalize(c);
   int product_top = qfp_top(product);
   int product_exp = product_unit + product_top;
   int common_exp = max(product_exp, addend.exponent);
   product = qfp_right_sticky(qfp_left(product, 116 - product_top), common_exp - product_exp);
   qfp_uint128 term = qfp_right_sticky(qfp_left(qfp_uint128(addend.mantissa, 0ul), 64),
                                       common_exp - addend.exponent);
   if (product_sign == addend_sign) {
      uint64_t sum = product.lo + term.lo;
      return qfp_pack(product_sign, qfp_uint128(sum, product.hi + term.hi + uint64_t(sum < product.lo)),
                      common_exp - 116);
   }
   if (product.hi == term.hi && product.lo == term.lo)
      return 0ul;
   bool product_larger = product.hi > term.hi || (product.hi == term.hi && product.lo > term.lo);
   qfp_uint128 large = product_larger ? product : term;
   qfp_uint128 small = product_larger ? term : product;
   uint64_t diff = large.lo - small.lo;
   return qfp_pack(product_larger ? product_sign : addend_sign,
                   qfp_uint128(diff, large.hi - small.hi - uint64_t(large.lo < small.lo)), common_exp - 116);
}
