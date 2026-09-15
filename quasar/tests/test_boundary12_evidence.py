import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2] / 'data/devices/SM-S926B'


class Boundary12Evidence(unittest.TestCase):
    def test_exact_programs(self):
        for index in (1023, 1024):
            prefix = f'2026-09-12-index{index}'
            captured = (ROOT / f'{prefix}-reference-01/capture/cs-001-map-009-h10-va100040000.bin').read_bytes()
            generated = (ROOT / f'{prefix}-encoder-01/generated.bin').read_bytes()
            self.assertEqual(len(generated), 65536)
            self.assertEqual(captured, generated)
            if index == 1024:
                self.assertEqual(generated[0x18:0x2c].hex(), 'ff02007e0010000007fc89bf000050e000004080')

    def test_invariant_submission_and_metadata(self):
        folder = ROOT / '2026-09-12-ten-steps-01'
        delta = json.loads((folder / 'diff-1-2.json').read_text())
        self.assertTrue(delta['ibs_equal'])
        self.assertEqual(sum(bool(f['changed_bytes']) for f in delta['files'].values()), 2)
        changes = delta['files']['cs-001-map-009-h10-va100040000.bin']
        self.assertEqual((changes['changed_bytes'], changes['changed_dwords']), (36, 12))
        self.assertTrue(all(int(d['offset'], 16) < 0x140 for d in changes['dwords']))

    def test_gpu_cases(self):
        for index in (1023, 1024):
            folder = ROOT / f'2026-09-12-index{index}-encoder-01'
            for case, value in enumerate(('13579be0', '2468ace1', '00000000', 'cafedead')):
                raw = (folder / f'case-{case}.log').read_bytes()
                meta = json.loads((folder / f'case-{case}.json').read_text(encoding='utf-8-sig'))
                self.assertEqual(meta['exitCode'], 0)
                self.assertEqual(hashlib.sha256(raw).hexdigest().upper(), meta['logSha256'])
                text = raw.decode()
                self.assertIn(f'case={case} rc=0 pass=1 fence=1 readback={value} guards=0', text)
                for op in ('CS_SUBMIT request=0xc0186444', 'WAIT_CS request=0xc0206449'):
                    self.assertIn(f'op={op} raw=0 errno=0', text)
                self.assertEqual(text.count('fault_count=0'), 2)
                self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'), 2)
                self.assertIn(f'changed_words={0 if case == 3 else 1} bad_guards=0', text)


if __name__ == '__main__':
    unittest.main()
