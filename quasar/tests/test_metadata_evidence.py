"""Audit saved metadata separation, not live GPU tests."""
import hashlib
import json
import unittest
from pathlib import Path
from test_program_evidence import words
from test_shader_evidence import opcodes

ROOT = Path(__file__).resolve().parents[2]
REPORT = ROOT / 'data/devices/SM-S926B/2026-09-07-metadata-01'
def log(name):
    return (REPORT / (name + '.log')).read_text(encoding='utf-8-sig')

class MetadataEvidence(unittest.TestCase):
    def test_provenance(self):
        for path in REPORT.glob('*.json'):
            record = json.loads(path.read_text(encoding='utf-8-sig'))
            if 'logSha256' in record:
                self.assertEqual(hashlib.sha256(path.with_suffix('.log').read_bytes()).hexdigest(), record['logSha256'].lower())
        build = ROOT / 'archive/radv-xclipse940/build-shader-metadata-20260907-01'
        record = json.loads((build / 'build-manifest.json').read_text(encoding='utf-8-sig'))
        digest = hashlib.sha256((build / 'sgpu-shader-probe').read_bytes()).hexdigest()
        self.assertEqual(digest, record['artifact']['Hash'].lower())
        self.assertIn(digest, log('identity-before'))

    def test_positive_runs(self):
        for name in ['baseline-submit', 'split-submit', 'split-zero-submit', 'split-zero-repeat']:
            text = log(name)
            self.assertIn('result=PASS status=0 fence_completed=1 memory_effect_verified=1', text)
            self.assertIn('changed_words=1 bad_guards=0', text)
            self.assertEqual(text.count('fault_count=0'), 2)
            self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'), 2)
            self.assertEqual(text.count('state2_flags=0x0'), 2)
            self.assertEqual(list(opcodes(text)).count(0x15), 1)
            self.assertNotIn(0x37, list(opcodes(text)))

    def test_isolated_ib_change(self):
        original, split = words(log('baseline-submit')), words(log('split-submit'))
        self.assertEqual(len(original), 256)
        self.assertEqual(len(split), 256)
        self.assertEqual([(original[i-1], a, b) for i, (a,b) in enumerate(zip(original,split)) if a!=b], [(0x241,0x240140,0x50140)])
        self.assertEqual(split, words(log('split-zero-submit')))

    def test_original_block_cleared(self):
        text = log('split-zero-submit')
        self.assertIn('metadata_va=0x100050140 original_zeroed=1 program_outside_metadata_unchanged=1', text)
        for i, value in enumerate(['00050140','00100001','00000000','0003dfac']):
            self.assertIn(f'metadata_dw[{i}]=0x{value} original_dw[{i}]=0x00000000', text)
        self.assertIn('role=shader handle=3 va=0x100240000', text)
        self.assertIn('role=descriptor handle=4 va=0x100050000', text)

    def test_controls(self):
        self.assertIn('prepared=PASS CS_not_called', log('split-prepare'))
        text=log('split-zero-no-dispatch')
        self.assertIn('no_dispatch_control=PASS', text)
        self.assertIn('changed_words=0 bad_guards=0', text)
        self.assertIn('fence_completed=1 memory_effect_verified=0', text)
        self.assertNotIn(0x15, list(opcodes(text)))

if __name__ == '__main__': unittest.main()
