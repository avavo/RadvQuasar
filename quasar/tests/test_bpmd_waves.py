import importlib.util
import struct
import unittest
from pathlib import Path


spec = importlib.util.spec_from_file_location(
    "bpmd_waves", Path(__file__).parents[1] / "scripts/analyze-bpmd-waves.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
NAMES = {"SQ_WAVE_VALID_AND_IDLE": 11, "SQ_WAVE_PC_LO": 264, "SQ_WAVE_PC_HI": 265}


def packet(kind, payload):
    return struct.pack("<III", kind, 1, len(payload)) + payload


def wave(bitmap, pc):
    values = [(11, bitmap), (264, pc & 0xffffffff), (265, pc >> 32)]
    return packet(7, struct.pack("<IIII", 0, len(values), 0, 99) +
                  b"".join(struct.pack("<II", *value) for value in values))


HEADER = bytes.fromhex("0d15ea5e01000400")
FOOTER = packet(5, bytes(4))


class WaveTests(unittest.TestCase):
    def test_unreadable_simd_is_not_a_shader(self):
        result = module.parse(HEADER + wave(0xbebebeef, 0xbebebeefbebebeef) +
                              FOOTER, NAMES)
        self.assertEqual(result["valid_waves"], 0)
        self.assertEqual(result["unreadable_slots_ignored"], 1)

    def test_stale_invalid_pc_is_ignored(self):
        result = module.parse(HEADER + wave(1, 0x8000012340) +
                              wave(1, 0x8000012340) + FOOTER, NAMES)
        self.assertEqual(result["valid_waves"], 1)
        self.assertEqual(result["invalid_slots_ignored"], 1)
        self.assertEqual(result["pc_counts"], {"0x0000008000012340": 1})

    def test_missing_footer(self):
        with self.assertRaises(ValueError):
            module.parse(HEADER + wave(1, 1), NAMES)

    def test_truncated_payload(self):
        with self.assertRaises(ValueError):
            module.parse(HEADER + wave(1, 1)[:-1], NAMES)

    def test_trailing_data(self):
        with self.assertRaises(ValueError):
            module.parse(HEADER + FOOTER + b"oops", NAMES)

    def test_bad_register_count(self):
        with self.assertRaises(ValueError):
            module.parse(HEADER + packet(7, struct.pack("<IIII", 0, 10, 0, 99)) +
                         FOOTER, NAMES)

    def test_bad_version(self):
        with self.assertRaises(ValueError):
            module.parse(bytes(8) + FOOTER, NAMES)
