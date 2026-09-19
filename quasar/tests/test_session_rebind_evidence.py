"""Program rebind evidence from one persistent SGPU session."""
import hashlib
import json
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]
REPORT = ROOT / 'data/devices/SM-S926B/2026-09-19-session-rebind-gpu-01'


class SessionRebindEvidence(unittest.TestCase):
    def capture(self, label, code=0):
        raw = (REPORT / f'{label}.log').read_bytes()
        meta = json.loads((REPORT / f'{label}.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(meta['exitCode'], code)
        self.assertEqual(meta['logSha256'], hashlib.sha256(raw).hexdigest().upper())
        return raw.decode('utf-8-sig')

    def test_rebind_completion_and_resources(self):
        text = self.capture('run')
        for marker, count in (
                ('op=CTX_ALLOC ', 1), ('op=GEM_CREATE ', 4), ('op=VA_MAP ', 4),
                ('op=BO_LIST_CREATE ', 1), ('op=CS_SUBMIT ', 3), ('op=WAIT_CS ', 3),
                ('wait_union_raw=0x0 status_valid=1', 3), ('fault_count=0', 7),
                ('hangs=0 reset=0 flags=0x0', 7), ('state2_flags=0x0', 7),
                ('op=BO_LIST_DESTROY ', 1), ('op=VA_UNMAP ', 4),
                ('op=GEM_CLOSE ', 4), ('op=CTX_FREE ', 1)):
            self.assertEqual(text.count(marker), count, marker)
        for marker in (
                'session_open=PASS context=1 bo_list=1',
                'session_rebind_begin after_seqno=1 context=1 bo_list=1 shader_handle=3 data_handle=2',
                'session_rebind=PASS after_seqno=1 same_context=1 same_bo_list=1 same_data_bo=1 '
                'output_cpu_writes=0 program_patch_dwords=1',
                'rebind_upload rc=0 pass=1 same_resources=1 seqno=1',
                'rebind_before rc=0 pass=1 readback=13579be0 seqno=1',
                'rebind_after rc=0 pass=1 readback=13579be1 seqno=2',
                'rebind_control rc=0 pass=1 readback=13579be1 seqno=3',
                'rebind_close rc=0 closed=1 deferred=0', 'session_rebind_gpu=PASS'):
            self.assertIn(marker, text)
        self.assertLess(text.index('cs_seqno=1'), text.index('session_rebind_begin'))
        self.assertLess(text.index('session_rebind=PASS'), text.index('cs_seqno=2'))

    def test_readback_guards_and_diagnostics(self):
        text = self.capture('run')
        for marker in (
                'readback=0x13579be0 expected=0x13579be0 changed_words=1 bad_guards=0',
                'readback=0x13579be1 expected=0x13579be1 changed_words=1 bad_guards=0',
                'readback=0x13579be1 expected=0x13579be1 changed_words=0 bad_guards=0'):
            self.assertIn(marker, text)
        self.assertEqual(text.count('ssbo_input_readback=13579bdf expected=13579bdf'), 3)
        pattern = re.compile(r'\b(sgpu|amdgpu|xclipse)\b.*(fault|hang|reset|timeout|error)|'
                             r'(fault|hang|reset).*\b(sgpu|amdgpu|xclipse)\b', re.I)
        self.assertFalse([line for line in self.capture('logcat-after').splitlines()
                          if pattern.search(line)])
        self.assertIn('Permission denied', self.capture('dmesg-before', 1))
        self.assertIn('Permission denied', self.capture('dmesg-after', 1))

    def test_identity_and_build_hash(self):
        identity = self.capture('identity')
        self.assertIn('SM-S926B', identity)
        self.assertIn('S926BXXSHDZH3', identity)
        inputs = json.loads((REPORT / 'inputs.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(inputs['binary']['Hash'],
                         'C07CED1293A4B1DAC0AFF70D6297ECFC4EA16A807E9C05036903F210D07FB685')


if __name__ == '__main__':
    unittest.main()
