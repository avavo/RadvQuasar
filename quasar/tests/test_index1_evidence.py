"""Audit preserved evidence; does not rerun hardware or replace live host tests."""
import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2] / 'data/devices/SM-S926B'
PREFIX = '2026-09-08-three-steps-'


class Index1Evidence(unittest.TestCase):
    def checked_log(self, directory, label):
        folder = ROOT / directory
        raw = (folder / f'{label}.log').read_bytes()
        meta = json.loads((folder / f'{label}.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(meta['exitCode'], 0)
        self.assertEqual(hashlib.sha256(raw).hexdigest().upper(), meta['logSha256'])
        return raw.decode()

    def test_exact_capture_delta_and_independent_emission(self):
        old = (ROOT / '2026-09-08-ssboread-reference-01/capture/cs-001-map-009-h10-va100040000.bin').read_bytes()
        new = (ROOT / (PREFIX + '01/capture/cs-001-map-009-h10-va100040000.bin')).read_bytes()
        self.assertEqual(len(new), 65536)
        self.assertEqual([i for i in range(0, len(new), 4) if old[i:i+4] != new[i:i+4]], [0x1c])
        self.assertEqual(new[0x1c:0x20], bytes.fromhex('040050e0'))
        self.assertEqual(new, (ROOT / (PREFIX + '02/generated-index1.bin')).read_bytes())

    def test_direct_gpu(self):
        for case, value in enumerate(('13579be0', '2468ace1', '00000000', 'cafedead')):
            text = self.checked_log(PREFIX + '02', f'case-{case}')
            self.assertIn(f'case={case} rc=0 pass=1 fence=1 readback={value} guards=0', text)
            self.assertIn('ssbo_seed index=1', text)
            self.assertIn('op=CS_SUBMIT request=0xc0186444 raw=0 errno=0', text)
            self.assertIn('op=WAIT_CS request=0xc0206449 raw=0 errno=0', text)

    def test_nir_gpu_and_regressions(self):
        for suffix, constant in (('03', 1), ('03-regression-ssbo', 2), ('03-regression-push', 66)):
            text = self.checked_log(PREFIX + suffix, 'run')
            for path in (0, 1):
                for case, value in enumerate((0x13579bdf+constant, 0x2468ace0+constant, constant-1, 0xcafedead)):
                    self.assertIn(f'NIR_TEST_RESULT path={path} case={case} rc=0 pass=1 readback={value:08x} fence=1', text)
            self.assertEqual(text.count('op=CS_SUBMIT request=0xc0186444 raw=0 errno=0'), 8)
            self.assertEqual(text.count('op=WAIT_CS request=0xc0206449 raw=0 errno=0'), 8)
            self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'), 16)
            self.assertEqual(text.count('fault_count=0'), 16)
            self.assertEqual(text.count('changed_words=1 bad_guards=0'), 6)
            self.assertEqual(text.count('changed_words=0 bad_guards=0'), 2)
            self.assertIn('nir_gpu_comparison=PASS', text)
            if suffix == '03':
                self.assertIn('XCLIPSE_IR set0.binding0.u32[1]', text)
                self.assertIn('semantic_reference=PASS', text)

    def test_live_host_matrix_and_boundaries(self):
        folder = ROOT / (PREFIX + '03-host')
        manifest = json.loads((folder / 'results.json').read_text())
        self.assertEqual((manifest['passed'], manifest['total']), (36, 36))
        self.assertFalse(manifest['gpu_tested'])
        for name in ('ssbo-index2', 'ssbo-index1-add2', 'ssbo-index-dynamic'):
            self.assertIn('XCLIPSE_NIR_REJECT:', (folder / f'{name}.stdout.log').read_text())
        self.assertIn('ssbo_index1_boundaries=PASS', (folder / 'encoder-boundaries.log').read_text())


if __name__ == '__main__':
    unittest.main()
