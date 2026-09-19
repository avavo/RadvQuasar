"""Borrowed Mesa-NIR boundary followed by the proven SGPU resource rebind."""
import hashlib
import json
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]
REPORT = ROOT / 'data/devices/SM-S926B/2026-09-19-radv-nir-seam-gpu-02'


class RadvNirSeamEvidence(unittest.TestCase):
    def capture(self, label, code=0):
        raw = (REPORT / f'{label}.log').read_bytes()
        meta = json.loads((REPORT / f'{label}.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(meta['exitCode'], code)
        self.assertEqual(meta['logSha256'], hashlib.sha256(raw).hexdigest().upper())
        return raw.decode('utf-8-sig')

    def test_borrowed_nir_and_fail_closed_gate(self):
        text = self.capture('run')
        self.assertEqual(text.count('=== Mesa 24.3.4 spirv_to_nir: raw NIR ==='), 1)
        for marker in (
                'nir_borrowed_lower_rc=0 gpu_opened=0 nir_owned_by_caller=1',
                'nir_borrowed_constructor_rc=0 gpu_opened=0',
                'radv_nir_seam rc=0 nir_owned_and_destroyed_by_caller=1 gpu_opened=0',
                'XCLIPSE_IR set0.binding0.u32[0] + 0x00000001 -> set0.binding0.u32[16]',
                'session_data_rebind=REJECT rc=-1 validation_before_ioctl=1 resources_unchanged=1',
                'nir_resource_rebind_before_fence rc=-1 pass=1 same_resources=1'):
            self.assertIn(marker, text)
        rejected = text.index('session_data_rebind=REJECT')
        confirmed = text.index('nir_resource_rebind_before_fence')
        self.assertNotIn('op=', text[rejected:confirmed])

    def test_gpu_completion_and_resource_switch(self):
        text = self.capture('run')
        for marker, count in (
                ('op=CTX_ALLOC ', 1), ('op=GEM_CREATE ', 4),
                ('op=REBIND_GEM_CREATE ', 1), ('op=VA_MAP ', 4),
                ('op=REBIND_VA_MAP ', 1), ('op=BO_LIST_CREATE ', 1),
                ('op=REBIND_BO_LIST_CREATE ', 1), ('op=CS_SUBMIT ', 3),
                ('op=WAIT_CS ', 3), ('fault_count=0', 7),
                ('hangs=0 reset=0 flags=0x0', 7), ('state2_flags=0x0', 7),
                ('op=REBIND_OLD_BO_LIST_DESTROY ', 1),
                ('op=BO_LIST_DESTROY ', 1), ('op=CTX_FREE ', 1)):
            self.assertEqual(text.count(marker), count, marker)
        for marker in (
                'session_data_rebind=PASS after_seqno=1 same_context=1 same_ib_bo=1 '
                'same_shader_bo=1 same_descriptor_bo=1 data_bo_changed=1 '
                'bo_list_changed=1 descriptor_patch_dwords=2 seed_once=2468ace0',
                'nir_resource_rebind_before rc=0 pass=1 readback=13579be0 seqno=1',
                'nir_resource_rebind_upload rc=0 pass=1 data_handle=5 old_data_handle=2 '
                'bo_list=2 old_bo_list=1 seqno=1',
                'nir_resource_rebind_after rc=0 pass=1 readback=2468ace1 seqno=2',
                'nir_resource_rebind_control rc=0 pass=1 readback=2468ace1 seqno=3',
                'nir_resource_rebind_close rc=0 closed=1 deferred=0',
                'nir_resource_rebind_gpu=PASS'):
            self.assertIn(marker, text)

    def test_provenance_and_diagnostics(self):
        inputs = json.loads((REPORT / 'inputs.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(inputs['binary']['Hash'],
                         '004586699D69502889077951D3D0DF6D31E718992DAEB7630A0CC27D562CD386')
        self.assertEqual(inputs['spirv']['Hash'],
                         'A27F0E27DD6AE86AF76207EA25EBECB59167AC02970822D700DE30BB321B39CE')
        run = json.loads((REPORT / 'run.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(run['logSha256'],
                         '8D063855DCA198E1A20B91B8EFAFA1CA3DDA36E1DAF8864E9F218EB99D5E95F9')
        identity = self.capture('identity')
        self.assertIn('SM-S926B', identity)
        self.assertIn('S926BXXSHDZH3', identity)
        pattern = re.compile(r'\b(sgpu|amdgpu|xclipse)\b.*(fault|hang|reset|timeout|error)|'
                             r'(fault|hang|reset).*\b(sgpu|amdgpu|xclipse)\b', re.I)
        self.assertFalse([line for line in self.capture('logcat-after').splitlines()
                          if pattern.search(line)])
        self.assertIn('Permission denied', self.capture('dmesg-before', 1))
        self.assertIn('Permission denied', self.capture('dmesg-after', 1))


if __name__ == '__main__':
    unittest.main()
