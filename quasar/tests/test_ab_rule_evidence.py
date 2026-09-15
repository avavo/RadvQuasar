import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2] / 'data/devices/SM-S926B'


class ABRuleEvidence(unittest.TestCase):
    def test_captured_anchors(self):
        for index in (1026, 16383):
            capture = (ROOT / f'2026-09-12-ab{index}-reference-01/capture/cs-001-map-009-h10-va100040000.bin').read_bytes()
            generated = (ROOT / f'2026-09-12-ab-rule{index}-gpu-01/generated.bin').read_bytes()
            self.assertEqual(capture, generated)
            self.assertEqual(len(generated), 65536)

    def test_new_points_not_captured(self):
        for index in (3, 65, 1022, 1027, 4097, 8193, 16382):
            generated = (ROOT / f'2026-09-12-ab-rule{index}-gpu-01/generated.bin').read_bytes()
            expected = (0xe0500000 | index*4) if index<1024 else index*4
            self.assertEqual(int.from_bytes(generated[0x1c:0x20], 'little'), expected)

    def test_hardware(self):
        for index in (1026, 16383, 3, 65, 1022, 1027, 4097, 8193, 16382):
            folder = ROOT / f'2026-09-12-ab-rule{index}-gpu-01'
            for case, value in enumerate(('13579be0','2468ace1','00000000','cafedead')):
                raw = (folder / f'case-{case}.log').read_bytes()
                meta = json.loads((folder / f'case-{case}.json').read_text(encoding='utf-8-sig'))
                self.assertEqual(meta['exitCode'], 0)
                self.assertEqual(hashlib.sha256(raw).hexdigest().upper(), meta['logSha256'])
                text = raw.decode()
                self.assertIn(f'addressing_rule=1 byte_offset={index*4}', text)
                self.assertIn(f'case={case} rc=0 pass=1 fence=1 readback={value} guards=0', text)
                for op in ('CS_SUBMIT request=0xc0186444', 'WAIT_CS request=0xc0206449'):
                    self.assertIn(f'op={op} raw=0 errno=0', text)
                self.assertEqual(text.count('fault_count=0'), 2)
                self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'), 2)
                self.assertIn(f'changed_words={0 if case==3 else 1} bad_guards=0', text)


if __name__ == '__main__':
    unittest.main()
