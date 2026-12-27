#!/usr/bin/env python3
"""Check whether unsigned packed float carriers can preserve BC6H half values."""


def narrow_positive_half(bits, mantissa_bits):
    """Round a finite nonnegative binary16 to an unsigned e5 float."""
    assert 0 <= bits <= 0x7BFF
    drop = 10 - mantissa_bits
    retained = bits >> drop
    discarded = bits & ((1 << drop) - 1)
    midpoint = 1 << (drop - 1)
    return (retained + (discarded > midpoint or
                        (discarded == midpoint and retained & 1))) << drop


def main():
    for precision in (6, 5):
        assert narrow_positive_half(0, precision) == 0
        assert narrow_positive_half(0x3C00, precision) == 0x3C00
        assert narrow_positive_half(0x3C01, precision) != 0x3C01
        # Verify ties-to-even and carry across an exponent boundary.
        step = 1 << (10 - precision)
        assert narrow_positive_half(0x3C00 + step // 2, precision) == 0x3C00
        assert narrow_positive_half(0x3C00 + step + step // 2, precision) == 0x3C00 + 2 * step
        assert narrow_positive_half(0x7BFF, precision) == 0x7C00
        changed = sum(narrow_positive_half(bits, precision) != bits for bits in range(0x7C00))
        print(f"e5m{precision}: {changed} of {0x7C00} finite positive half encodings change")
        assert changed > 0
    print("PASS: R11G11B10F cannot preserve all BC6H half values or signed values")


if __name__ == "__main__":
    main()
