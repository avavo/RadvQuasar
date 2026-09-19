"""Audit the direct NIR-program bridge followed by proven SGPU execution."""
import hashlib
import json
from pathlib import Path
import re
import unittest


ROOT = Path(__file__).resolve().parents[2]
REPORT = ROOT / 'data/devices/SM-S926B/2026-09-19-radv-shadow-bridge-gpu-01'


class RadvShadowBridgeGpuEvidence(unittest.TestCase):
    def capture(self, label, code=0):
        raw = (REPORT / f'{label}.log').read_bytes()
        meta = json.loads((REPORT / f'{label}.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(meta['exitCode'], code)
        self.assertEqual(meta['logSha256'], hashlib.sha256(raw).hexdigest().upper())
        return raw.decode('utf-8-sig')

    def test_bridge_bytes_and_gpu_completion(self):
        text = self.capture('run')
        for marker in (
                'radv_nir_bridge rc=0 bytes=65536 gpu_opened=0 nir_owned_by_caller=1',
                'radv_nir_program_bridge rc=0 bytes_equal_pipeline=1 bytes=65536 gpu_opened=0',
                'nir_resource_rebind_before_fence rc=-1 pass=1 same_resources=1',
                'nir_resource_rebind_before rc=0 pass=1 readback=13579be0 seqno=1',
                'nir_resource_rebind_after rc=0 pass=1 readback=2468ace1 seqno=2',
                'nir_resource_rebind_control rc=0 pass=1 readback=2468ace1 seqno=3',
                'nir_resource_rebind_gpu=PASS'):
            self.assertIn(marker, text)
        self.assertEqual(text.count('op=CS_SUBMIT '), 3)
        self.assertEqual(text.count('op=WAIT_CS '), 3)
        self.assertEqual(text.count('fault_count=0'), 7)

    def test_hashes_and_diagnostics(self):
        inputs = json.loads((REPORT / 'inputs.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(inputs['binary']['Hash'],
                         '7370D1DE78750771EDE8A39A6B8A358E8D6D5CC1C08609447F5C5CAB9163F773')
        self.assertEqual(hashlib.sha256((REPORT / 'run.log').read_bytes()).hexdigest().upper(),
                         '4E6F89CFDFADE5791BD96F489AB09AEE6A68BEBF7F983A6718A026F1A21338F6')
        pattern = re.compile(r'\b(sgpu|amdgpu|xclipse)\b.*(fault|hang|reset|timeout|error)|'
                             r'(fault|hang|reset).*\b(sgpu|amdgpu|xclipse)\b', re.I)
        self.assertFalse([line for line in self.capture('logcat-after').splitlines()
                          if pattern.search(line)])
        self.assertIn('Permission denied', self.capture('dmesg-before', 1))
        self.assertIn('Permission denied', self.capture('dmesg-after', 1))


if __name__ == '__main__':
    unittest.main()
