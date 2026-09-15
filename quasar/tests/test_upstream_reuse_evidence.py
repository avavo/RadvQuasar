"""Offline audit of upstream pass reuse; no GPU execution claim."""
import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2] / 'data/devices/SM-S926B'
REPORT = ROOT / '2026-09-08-upstream-reuse-host-01'


class UpstreamReuseEvidence(unittest.TestCase):
    def test_matrix(self):
        result = json.loads((REPORT / 'results.json').read_text())
        self.assertEqual((result['passed'], result['total']), (57, 57))
        self.assertFalse(result['gpu_tested'])
        self.assertEqual(sum(t['name'].endswith('-exact-bytes') for t in result['tests']), 6)

    def test_full_bytes_and_proven_ssbo(self):
        for name, direct in (('fold-literal', 'add-66'), ('fold-wrap', 'add-1'),
                             ('fold-index1', 'ssbo-index1'), ('identity-mul', 'add-1'),
                             ('identity-xor', 'add-2'), ('identity-ssbo', 'ssbo-index1')):
            program = (REPORT / f'{name}.bin').read_bytes()
            self.assertEqual(len(program), 65536)
            self.assertEqual(program, (REPORT / f'{direct}.bin').read_bytes())
            record = next(t for t in json.loads((REPORT / 'results.json').read_text())['tests']
                          if t['name'] == name+'-exact-bytes')
            self.assertEqual(hashlib.sha256(program).hexdigest(), record['program_sha256'])
        self.assertEqual((REPORT / 'ssbo-index1.bin').read_bytes(),
                         (ROOT / '2026-09-08-three-steps-02/generated-index1.bin').read_bytes())

    def test_rejections_and_real_transformation(self):
        for name in ('live-xor-rejected', 'fold-index2-rejected', 'ssbo-index1-add2'):
            self.assertIn('XCLIPSE_NIR_REJECT:', (REPORT / f'{name}.stdout.log').read_text())
        text = (REPORT / 'identity-mul.stdout.log').read_text()
        raw, canonical = text.split('=== Canonical NIR, before Xclipse lowering ===')
        self.assertIn('imul', raw)
        self.assertNotIn('imul', canonical)
        self.assertIn('iadd', canonical)


if __name__ == '__main__':
    unittest.main()
