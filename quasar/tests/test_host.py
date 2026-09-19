"""Execute the real portable C functions on Windows. No GPU emulation."""
import ctypes
from pathlib import Path
import random
import re
import sys
import unittest

lib = ctypes.CDLL(sys.argv.pop(1))
u64 = ctypes.c_uint64
lib.sgpu_memory_layout.argtypes = [u64, u64, u64, u64, ctypes.POINTER(u64)]
lib.sgpu_memory_layout.restype = ctypes.c_int
lib.xclipse_profile_xclipse940.restype = ctypes.c_void_p
for name in ("xclipse_profile_default_for_ids", "xclipse_profile_for_drm"):
    fn = getattr(lib, name)
    fn.argtypes = [ctypes.c_uint32, ctypes.c_uint32]
    fn.restype = ctypes.c_void_p


class PortableTests(unittest.TestCase):
    def layout(self, start, end, alignment, size):
        result = u64(0xDEADBEEF)
        status = lib.sgpu_memory_layout(start, end, alignment, size, ctypes.byref(result))
        if status:
            self.assertEqual(result.value, 0xDEADBEEF, "failure modified output")
        return status, result.value

    def test_captured_range(self):
        self.assertEqual(self.layout(0x8000000, 0x800000000000, 4096, 65536), (0, 0x8000000))

    def test_rounding_and_exact_fit(self):
        self.assertEqual(self.layout(1, 8192, 4096, 4096), (0, 4096))
        self.assertEqual(self.layout(1, 8191, 4096, 4096)[0], -34)

    def test_invalid_inputs(self):
        for alignment, size in [(0, 4096), (3, 4096), (4096, 0), (4096, 4095)]:
            self.assertEqual(self.layout(0, 65536, alignment, size)[0], -22)
        self.assertEqual(lib.sgpu_memory_layout(0, 65536, 4096, 4096, None), -22)

    def test_overflow_and_reversed_range(self):
        maximum = (1 << 64) - 1
        self.assertEqual(self.layout(maximum, maximum, 4096, 4096)[0], -22)
        self.assertEqual(self.layout(8192, 4096, 4096, 4096)[0], -34)
        self.assertEqual(self.layout(4096, maximum, 4096, maximum - 4095)[0], -34)

    def test_random_valid_ranges(self):
        rng = random.Random(940)
        for _ in range(2000):
            alignment = 1 << rng.randrange(0, 17)
            start = rng.randrange(0, 1 << 48)
            size = alignment * rng.randrange(1, 1024)
            expected = ((start + alignment - 1) // alignment) * alignment
            status, address = self.layout(start, expected + size, alignment, size)
            self.assertEqual((status, address), (0, expected))
            self.assertEqual(self.layout(start, expected + size - 1, alignment, size)[0], -34)

    def test_ids_are_not_interchangeable(self):
        profile = lib.xclipse_profile_xclipse940()
        self.assertTrue(profile)
        self.assertEqual(lib.xclipse_profile_for_drm(147, 0x73A0), profile)
        self.assertEqual(lib.xclipse_profile_default_for_ids(0x144D, 0x02600200), profile)
        self.assertIsNone(lib.xclipse_profile_default_for_ids(0x144D, 0x02600000))
        self.assertIsNone(lib.xclipse_profile_for_drm(147, 0x02600000))
        self.assertIsNone(lib.xclipse_profile_default_for_ids(0x144D, 0x73A0))
        self.assertIsNone(lib.xclipse_profile_for_drm(0, 0x73A0))

    def test_profile_matches_versioned_device_evidence(self):
        capture = (Path(__file__).resolve().parents[2] / 'data/devices/SM-S926B' /
                   '2026-09-19-radv-icd-probe-01/profile.log')
        text = capture.read_text(encoding='utf-8')
        match = re.search(r'chip_rev=(0x[0-9a-fA-F]+)', text)
        self.assertIsNotNone(match)
        self.assertEqual(lib.xclipse_profile_default_for_ids(
            0x144D, int(match.group(1), 16)),
            lib.xclipse_profile_xclipse940())


if __name__ == "__main__":
    unittest.main()
