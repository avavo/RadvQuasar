import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / 'data/devices/SM-S926B'


class StrideEvidence(unittest.TestCase):
    def test_all_captured_bytes_equal(self):
        a = DATA / '2026-09-12-stride4-reference-01/capture'
        b = DATA / '2026-09-12-stride16-reference-01/capture'
        names = sorted(p.name for p in a.glob('*.bin'))
        self.assertEqual(len(names), 14)
        self.assertEqual(names, sorted(p.name for p in b.glob('*.bin')))
        for name in names:
            self.assertEqual((a / name).read_bytes(), (b / name).read_bytes())
        self.assertEqual((a / 'cs-001-map-009-h10-va100040000.bin').read_bytes(),
                         (DATA / '2026-09-12-stride-encoder-01/generated.bin').read_bytes())

    def test_distinct_spirv_layouts(self):
        for stride, text in ((4, 'ArrayStride 4'), (16, 'ArrayStride 16')):
            folder = ROOT / f'archive/radv-xclipse940/build-stride{stride}-reference-20260912-01'
            self.assertIn(text, (folder / 'reference.spvasm').read_text())
            log = (DATA / f'2026-09-12-stride{stride}-reference-01/reference.log').read_text()
            self.assertIn('mismatches=0 vendor_shader=PASS', log)
        self.assertNotEqual((ROOT / 'archive/radv-xclipse940/build-stride4-reference-20260912-01/reference.spv').read_bytes(),
                            (ROOT / 'archive/radv-xclipse940/build-stride16-reference-20260912-01/reference.spv').read_bytes())

    def test_direct_submit(self):
        folder = DATA / '2026-09-12-stride-encoder-01'
        for case, value in enumerate(('13579be0', '2468ace1', '00000000', 'cafedead')):
            raw = (folder / f'case-{case}.log').read_bytes()
            meta = json.loads((folder / f'case-{case}.json').read_text(encoding='utf-8-sig'))
            self.assertEqual(meta['exitCode'], 0)
            self.assertEqual(hashlib.sha256(raw).hexdigest().upper(), meta['logSha256'])
            text = raw.decode()
            self.assertIn(f'case={case} rc=0 pass=1 fence=1 readback={value} guards=0', text)
            self.assertIn('ssbo_seed index=4', text)
            self.assertIn('op=CS_SUBMIT request=0xc0186444 raw=0 errno=0', text)
            self.assertIn('op=WAIT_CS request=0xc0206449 raw=0 errno=0', text)
            self.assertEqual(text.count('fault_count=0'), 2)
            self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'), 2)
            self.assertIn(f'changed_words={0 if case == 3 else 1} bad_guards=0', text)


if __name__ == '__main__':
    unittest.main()
