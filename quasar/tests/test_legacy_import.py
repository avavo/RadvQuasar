"""Regression evidence: audit exact ELF instructions without executing vendor code.

Hashes pin this finding to the supplied artifacts. Other versions require a new
audit; a test failure must not be 'fixed' by blindly changing expected hashes.
"""
import hashlib
from pathlib import Path
import struct
import unittest

ROOT = Path(__file__).resolve().parents[2]


class Elf:
    def __init__(self, path, sha256):
        self.data = path.read_bytes()
        if hashlib.sha256(self.data).hexdigest().upper() != sha256:
            raise ValueError(f"Artifact differs from audited hash: {path}")
        if self.data[:6] != b"\x7fELF\x02\x01":
            raise ValueError("Expected little-endian ELF64")
        if struct.unpack_from("<H", self.data, 18)[0] != 183:
            raise ValueError("Expected AArch64")

    def at(self, va, size):
        phoff = struct.unpack_from("<Q", self.data, 32)[0]
        entsize, count = struct.unpack_from("<HH", self.data, 54)
        for i in range(count):
            kind, _, offset, start, _, length, _, _ = struct.unpack_from(
                "<IIQQQQQQ", self.data, phoff + i * entsize)
            if kind == 1 and start <= va and va + size <= start + length:
                index = offset + va - start
                return self.data[index:index + size]
        raise ValueError(f"Unmapped address: {va:#x}")

    def instruction(self, va):
        return struct.unpack("<I", self.at(va, 4))[0]


class LegacyImportAudit(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.old = Elf(ROOT / "packages/radv_xclipse_s24_package/bin/test_standalone",
                      "259925A6975D8E280466901A97EB0FE32AFFA19758C24F73C08E6FD4DFBC9C6E")
        cls.vendor = Elf(ROOT / "vendor/libdrm_sgpu.so",
                         "8CE6C7735DED02D05D2F19998BC64EFCE65F20A42F38773845DA342DA8021373")

    def test_import_symbol(self):
        self.assertEqual(self.old.at(0xC3D, 17), b"amdgpu_bo_import\0")
        # dlsym result saved at x26+0x808 and retrieved for this call.
        self.assertEqual(self.old.instruction(0x50C4), 0xF9040740)
        self.assertEqual(self.old.instruction(0x5348), 0xF9440748)

    def test_legacy_passes_type_one(self):
        self.assertEqual(self.old.instruction(0x5358), 0x52800021)  # mov w1,#1
        self.assertEqual(self.old.instruction(0x5360), 0xD63F0100)  # blr x8

    def test_vendor_dma_buf_branch_requires_two(self):
        self.assertEqual(self.vendor.instruction(0x10868), 0x2A0103F7)  # w23=w1
        self.assertEqual(self.vendor.instruction(0x10878), 0x71000AFF)  # cmp w23,#2
        self.assertEqual(self.vendor.instruction(0x1087C), 0x54000561)  # b.ne 10928
        self.assertEqual(self.vendor.instruction(0x1088C), 0x940014C9)  # bl PRIME

    def test_type_one_returns_minus_one_before_prime(self):
        self.assertEqual(self.vendor.instruction(0x10928), 0x1280001A)  # w26=-1
        self.assertEqual(self.vendor.instruction(0x10934), 0x710006FF)  # cmp w23,#1
        self.assertEqual(self.vendor.instruction(0x10938), 0x54000760)  # b.eq 10a24
        self.assertEqual(self.vendor.instruction(0x10A2C), 0x2A1A03E0)  # w0=w26

    def test_output_has_two_64_bit_fields(self):
        self.assertEqual(self.vendor.instruction(0x10B38), 0xA9002299)  # stp x25,x8,[x20]

    def test_legacy_false_success_exit(self):
        self.assertEqual(self.old.instruction(0x548C), 0x2A1F03E0)  # w0=0 after failures


if __name__ == "__main__":
    unittest.main()
