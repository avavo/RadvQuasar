"""Frozen bit17/resource256 evidence, never submits or recaptures."""
import hashlib
import json
from pathlib import Path
import re
import struct
import unittest

ROOT = Path(__file__).resolve().parents[2]
DEVICE = ROOT / 'data/devices/SM-S926B'
REVIEW = DEVICE / '2026-09-14-ab-resource256-01'


class ABResource256Evidence(unittest.TestCase):
    def log(self, folder, label, code=0):
        directory = REVIEW if folder is None else DEVICE / ('2026-09-14-ab256-' + folder)
        raw = (directory / f'{label}.log').read_bytes()
        meta = json.loads((directory / f'{label}.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(meta['exitCode'], code)
        self.assertEqual(hashlib.sha256(raw).hexdigest().upper(), meta['logSha256'])
        return raw.decode('utf-8-sig')

    def test_gpu_and_resource_regressions(self):
        for folder in ('baseline-01','index32768','index32769','index32770','reg0','reg1','reg2','reg128-lastword'):
            size = 131072 if folder == 'reg128-lastword' else 65536 if folder.startswith('reg') else 262144
            build = '01' if folder == 'baseline-01' else '02'
            manifest = ROOT / f'archive/radv-xclipse940/build-ab256-client-20260914-{build}/build-manifest.json'
            sha = json.loads(manifest.read_text(encoding='utf-8-sig'))['artifact']['Hash'].lower()
            self.assertTrue(self.log(folder,'binary-sha256').startswith(sha + ' '))
            for case, value in enumerate(('13579be0','2468ace1','00000000','cafedead')):
                text = self.log(folder,f'case-{case}')
                self.assertIn(f'case={case} rc=0 pass=1 fence=1 readback={value} guards=0', text)
                self.assertIn(f'role=output handle=2 va=0x300080000 bytes={size}', text)
                self.assertIn(f'guard_scan_bytes={size} guard_scan_words={size//4}', text)
                self.assertIn(f'descriptor=00080000,00000003,{size:08x},30014fac', text)
                for role in ('ib','shader','descriptor'):
                    self.assertRegex(text, rf'role={role} handle=\d+ va=0x[0-9a-f]+ bytes=65536 ')
                for op in ('CS_SUBMIT request=0xc0186444','WAIT_CS request=0xc0206449'):
                    self.assertIn(f'op={op} raw=0 errno=0', text)
                self.assertIn('wait_union_raw=0x0 status_valid=1', text)
                for marker in ('fault_count=0','hangs=0 reset=0 flags=0x0','state2_flags=0x0'):
                    self.assertEqual(text.count(marker), 2)
                self.assertIn(f'changed_words={0 if case==3 else 1} bad_guards=0', text)
                if case == 3:
                    self.assertIn('no_dispatch_control=PASS', text)
                self.assertIn('program_outside_metadata_unchanged=1', text)
                if not folder.startswith('reg'):
                    old = (DEVICE / f'2026-09-14-ab128-index16384/case-{case}.log').read_text()
                    ib = lambda s: re.findall(r'ib\[\d+\]=0x[0-9a-f]+', s)
                    self.assertEqual(len(ib(text)), 256)
                    self.assertEqual(ib(text), ib(old))
            self.log(folder,'after-logcat')
            self.assertIn('Permission denied', self.log(folder,'after-dmesg',1))

    def test_reference_all_maps(self):
        def maps(name):
            return {int(re.search(r'-map-(\d+)-', p.name)[1]): p.read_bytes()
                    for p in (DEVICE/name/'capture').glob('*.bin')}
        old = maps('2026-09-14-ab128-reference-01')
        new = maps('2026-09-14-ab256-reference-01')
        self.assertEqual(set(old), set(range(14)))
        self.assertEqual(set(new), set(old))
        for k in set(old)-{8,9,10}:
            self.assertEqual(old[k],new[k],f'map{k}')
        expected = bytearray(old[9])
        struct.pack_into('<I',expected,0x1c,0x20000)
        self.assertEqual(expected,new[9])
        self.assertEqual([i for i in range(len(new[9])) if old[9][i]!=new[9][i]], [0x1e])
        descriptor = bytearray(old[10])
        struct.pack_into('<I',descriptor,8,262144)
        self.assertEqual(descriptor,new[10])
        data = bytearray(struct.pack('<I',0xcafedead)*65536)
        struct.pack_into('<I',data,0x20000,0x13579bdf)
        self.assertEqual(data,new[8])
        ibs = [json.loads((REVIEW/f'index{i}-manifest.json').read_text())['ibs'] for i in (1,2)]
        self.assertEqual([(x['size'],x['bytes']) for x in ibs[0]], [(x['size'],x['bytes']) for x in ibs[1]])
        self.assertEqual([x['va'] for x in ibs[1]], ['0x30002a000','0x3000c0000'])
        text = self.log('reference-01','reference')
        self.assertIn('vkWaitForFences(device,1,&fence,VK_TRUE,2000000000) result=0', text)
        self.assertIn('readback=13579be0 expected=13579be0 mismatches=0', text)
        self.log('reference-01','after-logcat')
        self.assertIn('Permission denied',self.log('reference-01','after-dmesg',1))

    def test_anchor_and_predictions(self):
        capture = (DEVICE/'2026-09-14-ab256-reference-01/capture/cs-001-map-009-h10-va100040000.bin').read_bytes()
        self.assertEqual(len(capture),65536)
        for index in (32768,32769,32770):
            expected = bytearray(capture)
            struct.pack_into('<I',expected,0x1c,index*4)
            self.assertEqual((DEVICE/f'2026-09-14-ab256-index{index}/generated.bin').read_bytes(),expected)
            self.assertIn('native_capture_files_opened=0',self.log(f'index{index}','emit'))

    def test_rejections(self):
        for name, code in (('reject-neighbor',2),('reject-oob',2),('reject-128k',2),('reject-add2',1)):
            text = self.log(None,name,code)
            self.assertNotIn('op=',text)
        self.assertIn('ssbo_encoder_rc=-22',self.log(None,'reject-add2',1))
        self.log(None,'rejected-files-absent')
        text = self.log(None,'nir-reject',1)
        self.assertIn('nir_frontend_rc=0 gpu_opened=0',text)
        self.assertIn('nir_lower_rc=-129 gpu_opened=0',text)

    def test_push_regression(self):
        text = self.log('push66','run')
        for path in (0,1):
            for case, value in enumerate(('13579c21','2468ad22','00000041','cafedead')):
                self.assertIn(f'NIR_TEST_RESULT path={path} case={case} rc=0 pass=1 readback={value} fence=1',text)
        for marker in ('fault_count=0','hangs=0 reset=0 flags=0x0','state2_flags=0x0'):
            self.assertEqual(text.count(marker),16)
        self.assertEqual(text.count('bad_guards=0'),8)
        self.assertEqual(text.count('WAIT_CS request=0xc0206449 raw=0 errno=0'),8)
        self.assertIn('nir_gpu_comparison=PASS',text)
        self.log('push66','logcat-after')
        self.assertIn('Permission denied',self.log('push66','dmesg-after',1))


if __name__ == '__main__':
    unittest.main()
