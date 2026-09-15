"""Quasar/XIR evidence: host equivalence, real GPU checks, preserved failure."""
import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
DEVICE = ROOT / 'data/devices/SM-S926B'


class XIREvidence(unittest.TestCase):
    def log(self, directory, label, code=0):
        raw = (directory/f'{label}.log').read_bytes()
        meta = json.loads((directory/f'{label}.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(meta['exitCode'],code)
        self.assertEqual(hashlib.sha256(raw).hexdigest().upper(),meta['logSha256'])
        return raw.decode('utf-8-sig')

    def test_host_byte_equivalence(self):
        current = DEVICE/'2026-09-14-quasar-host-01'
        old = DEVICE/'2026-09-14-ab256-nir-host-01'
        result = json.loads((current/'results.json').read_text())
        self.assertEqual((result['passed'],result['total']),(76,76))
        self.assertFalse(result['gpu_tested'])
        programs = list(current.glob('*.bin'))
        self.assertEqual(len(programs),12)
        for p in programs:
            self.assertEqual(len(p.read_bytes()),65536)
            self.assertEqual(p.read_bytes(),(old/p.name).read_bytes())
        for name, offset in (('ssbo-read','0'),('offset-1023','ffc'),('offset-1024','1000'),('offset-1025','1004')):
            text = (current/f'{name}.stdout.log').read_text()
            self.assertIn('xir_lower_rc=0 gpu_opened=0',text)
            self.assertIn(f'load=set0.binding0+0x{offset} store=set0.binding0+0x40',text)
        unit = (DEVICE/'2026-09-14-quasar-rename-01/xir-unit.log').read_text(encoding='utf-8-sig')
        self.assertIn('positives=17 negatives=31',unit)

    def test_gpu(self):
        for name in ('ssbo0','ssbo1023','ssbo1024','ssbo1025','push66'):
            directory = DEVICE/f'2026-09-14-quasar-xir-{name}-02'
            text = self.log(directory,'run')
            self.assertIn('xir_lower_rc=0 gpu_opened=0',text)
            self.assertIn('absolute_va=none',text)
            self.assertIn('nir_gpu_comparison=PASS',text)
            outputs = ('13579c21','2468ad22','00000041','cafedead') if name=='push66' else ('13579be0','2468ace1','00000000','cafedead')
            for path in (0,1):
                for case,value in enumerate(outputs):
                    self.assertIn(f'NIR_TEST_RESULT path={path} case={case} rc=0 pass=1 readback={value} fence=1',text)
            for marker in ('fault_count=0','hangs=0 reset=0 flags=0x0','state2_flags=0x0'):
                self.assertEqual(text.count(marker),16)
            for marker in ('CS_SUBMIT request=0xc0186444 raw=0 errno=0','WAIT_CS request=0xc0206449 raw=0 errno=0','bad_guards=0'):
                self.assertEqual(text.count(marker),8)
            self.assertEqual(text.count('no_dispatch_control=PASS'),2)
            self.log(directory,'logcat-after')
            self.assertIn('Permission denied',self.log(directory,'dmesg-after',1))

    def test_pre_submit_disconnect_preserved(self):
        directory = DEVICE/'2026-09-14-quasar-xir-ssbo0'
        self.assertIn('not found',self.log(directory,'create',1))
        self.assertFalse((directory/'run.log').exists())

    def test_rename_and_archive(self):
        self.assertIn("project('quasar'",(ROOT/'quasar/meson.build').read_text())
        self.assertIn('Quasar',(ROOT/'README.md').read_text())
        self.assertTrue((ROOT/'quasar/src/sgpu_xir.c').is_file())
        self.assertFalse((ROOT/'radv-xclipse940').exists())
        self.assertTrue((ROOT/'archive/radv-xclipse940/build-ab256-client-20260914-02/build-manifest.json').is_file())
        record = json.loads((DEVICE/'2026-09-14-quasar-rename-01/root-rename.json').read_text())
        self.assertFalse(record['rootMoved'])
        self.assertEqual(record['status'],'blocked_by_open_handle')


if __name__ == '__main__':
    unittest.main()
