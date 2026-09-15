"""Audit saved program relocation hardware evidence; no host GPU execution."""
import hashlib
import json
import re
import unittest
from pathlib import Path
from test_shader_evidence import opcodes

ROOT = Path(__file__).resolve().parents[2]
REPORT = ROOT / 'data/devices/SM-S926B/2026-09-07-program-01'

def log(name):
    return (REPORT / (name + '.log')).read_text(encoding='utf-8-sig')

def words(text):
    return [int(x, 16) for x in re.findall(r'ib\[\d+\]=0x([0-9a-f]+)', text)]

class ProgramEvidence(unittest.TestCase):
    def test_log_hashes(self):
        for path in REPORT.glob('*.json'):
            record = json.loads(path.read_text(encoding='utf-8-sig'))
            if 'logSha256' not in record:
                continue
            self.assertEqual(hashlib.sha256(path.with_suffix('.log').read_bytes()).hexdigest(), record['logSha256'].lower())

    def test_positive_completion_effect_and_context(self):
        for name, value in [('baseline-submit', '13579bdf'), ('program-submit', '13579bdf'), ('program-repeat', '2468ace0')]:
            text = log(name)
            self.assertIn('result=PASS status=0 fence_completed=1 memory_effect_verified=1', text)
            self.assertIn(f'readback=0x{value} expected=0x{value} changed_words=1 bad_guards=0', text)
            self.assertEqual(text.count('fault_count=0'), 2)
            self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'), 2)
            self.assertEqual(text.count('state2_flags=0x0'), 2)
            self.assertIn('op=CS_SUBMIT request=0xc0186444 raw=0 errno=0', text)
            self.assertIn('op=WAIT_CS request=0xc0206449 raw=0 errno=0', text)
            self.assertEqual(list(opcodes(text)).count(0x15), 1)
            self.assertNotIn(0x37, list(opcodes(text)))

    def test_only_two_ib_address_fields_changed(self):
        baseline, relocated = words(log('baseline-submit')), words(log('program-submit'))
        self.assertEqual(len(baseline), 256)
        self.assertEqual(len(relocated), 256)
        changes = [(baseline[i-1], a, b) for i, (a, b) in enumerate(zip(baseline, relocated)) if a != b]
        self.assertEqual(changes, [(0x20c, 0x01000400, 0x01002400), (0x241, 0x40140, 0x240140)])
        text = log('program-submit')
        self.assertIn('role=shader handle=3 va=0x100240000', text)
        self.assertNotIn('role=shader handle=3 va=0x100040000', text)
        self.assertIn('program_patch_offset=0x140 before=0x00040140 after=0x00240140', text)
        self.assertIn('program_changed_dwords=1 instruction_prefix_unchanged=1', text)

    def test_prepare_and_negative_control(self):
        self.assertIn('prepared=PASS CS_not_called', log('program-prepare'))
        self.assertNotIn('op=CS_SUBMIT', log('program-prepare'))
        text = log('program-no-dispatch')
        self.assertIn('no_dispatch_control=PASS', text)
        self.assertIn('changed_words=0 bad_guards=0', text)
        self.assertIn('fence_completed=1 memory_effect_verified=0', text)
        self.assertNotIn(0x15, list(opcodes(text)))

    def test_binary_provenance(self):
        build = ROOT / 'archive/radv-xclipse940/build-shader-program-20260907-01'
        record = json.loads((build / 'build-manifest.json').read_text(encoding='utf-8-sig'))
        digest = hashlib.sha256((build / 'sgpu-shader-probe').read_bytes()).hexdigest()
        self.assertEqual(digest, record['artifact']['Hash'].lower())
        self.assertIn(digest, log('identity-before'))

if __name__ == '__main__':
    unittest.main()
