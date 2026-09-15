"""Frozen last-word prediction, no capture or GPU execution by this audit."""
import hashlib
import json
from pathlib import Path
import re
import struct
import unittest

ROOT = Path(__file__).resolve().parents[2]
DEVICE = ROOT / 'data/devices/SM-S926B'
REPORT = DEVICE / '2026-09-14-ab128-lastword-01'


class ABLastwordEvidence(unittest.TestCase):
    def log(self, label, code=0):
        raw = (REPORT / f'{label}.log').read_bytes()
        meta = json.loads((REPORT / f'{label}.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(meta['exitCode'], code)
        self.assertEqual(hashlib.sha256(raw).hexdigest().upper(), meta['logSha256'])
        return raw.decode('utf-8-sig')

    def test_predicted_literal_only(self):
        anchor = (DEVICE / '2026-09-14-ab128-index16384/generated.bin').read_bytes()
        generated = (REPORT / 'generated.bin').read_bytes()
        self.assertEqual(len(generated), 65536)
        expected = bytearray(anchor)
        struct.pack_into('<I', expected, 0x1c, 0x1fffc)
        self.assertEqual(generated, expected)
        self.assertEqual([i for i in range(len(anchor)) if anchor[i] != generated[i]], [0x1c,0x1d])
        self.assertIn('native_capture_files_opened=0', self.log('emit'))
        build = ROOT / 'archive/radv-xclipse940/build-ab128-lastword-20260914-01/build-manifest.json'
        sha = json.loads(build.read_text(encoding='utf-8-sig'))['artifact']['Hash'].lower()
        self.assertTrue(self.log('binary-sha256').startswith(sha + ' '))

    def test_gpu_completion_readback_guards(self):
        for case, value in enumerate(('13579be0','2468ace1','00000000','cafedead')):
            text = self.log(f'case-{case}')
            self.assertIn(f'case={case} rc=0 pass=1 fence=1 readback={value} guards=0', text)
            self.assertIn('addressing_rule=1 byte_offset=131068', text)
            self.assertIn('ssbo_seed index=32767', text)
            self.assertIn('role=output handle=2 va=0x300080000 bytes=131072', text)
            self.assertIn('descriptor=00080000,00000003,00020000,30014fac', text)
            self.assertIn('guard_scan_bytes=131072 guard_scan_words=32768', text)
            for op in ('CS_SUBMIT request=0xc0186444','WAIT_CS request=0xc0206449'):
                self.assertIn(f'op={op} raw=0 errno=0', text)
            self.assertIn('wait_union_raw=0x0 status_valid=1', text)
            for marker in ('fault_count=0','hangs=0 reset=0 flags=0x0','state2_flags=0x0'):
                self.assertEqual(text.count(marker), 2)
            self.assertIn(f'changed_words={0 if case==3 else 1} bad_guards=0', text)
            self.assertIn(f'memory_effect_verified={int(case!=3)}', text)
            self.assertIn('program_outside_metadata_unchanged=1', text)
            if case == 3:
                self.assertIn('no_dispatch_control=PASS', text)
            anchor = (DEVICE / f'2026-09-14-ab128-index16384/case-{case}.log').read_text()
            ib = lambda s: re.findall(r'ib\[\d+\]=0x[0-9a-f]+', s)
            self.assertEqual(len(ib(text)), 256)
            self.assertEqual(ib(anchor), ib(text))
        self.log('after-logcat')
        self.assertIn('Permission denied', self.log('after-dmesg',1))

    def test_rejections_before_gpu(self):
        for label, code in (('reject-neighbor',2),('reject-oob',2),('reject-64k',2),('reject-add2',1)):
            text = self.log(label,code)
            self.assertNotIn('CS_SUBMIT', text)
            self.assertNotIn('op=', text)
        self.assertIn('ssbo_encoder_rc=-22', self.log('reject-add2',1))
        self.log('rejected-files-absent')
        text = self.log('nir-reject',1)
        self.assertIn('nir_frontend_rc=0 gpu_opened=0', text)
        self.assertIn('nir_lower_rc=-129 gpu_opened=0', text)


if __name__ == '__main__':
    unittest.main()
