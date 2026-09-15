"""Frozen 2026-09-14 hardware evidence; no GPU submits from this audit."""
import hashlib
import json
from pathlib import Path
import re
import struct
import unittest

ROOT = Path(__file__).resolve().parents[2] / 'data/devices/SM-S926B'
PREFIX = '2026-09-14-ab128-'


class ABResource128Evidence(unittest.TestCase):
    def log(self, folder, label, exit_code=0):
        directory = ROOT / (PREFIX + folder)
        raw = (directory / f'{label}.log').read_bytes()
        meta = json.loads((directory / f'{label}.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(meta['exitCode'], exit_code)
        self.assertEqual(hashlib.sha256(raw).hexdigest().upper(), meta['logSha256'])
        return raw.decode()

    def test_gpu_and_resource_sizes(self):
        for folder in ('baseline-01','index16384','index16385','index16386','reg0','reg1','reg2'):
            size = 65536 if folder.startswith('reg') else 131072
            build = '01' if folder == 'baseline-01' else '02'
            manifest = ROOT.parents[2] / f'archive/radv-xclipse940/build-ab128-client-20260914-{build}/build-manifest.json'
            expected_sha = json.loads(manifest.read_text(encoding='utf-8-sig'))['artifact']['Hash'].lower()
            self.assertTrue(self.log(folder,'binary-sha256').startswith(expected_sha + ' '))
            for case, value in enumerate(('13579be0','2468ace1','00000000','cafedead')):
                text = self.log(folder, f'case-{case}')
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

    def test_baseline_ib_and_bit16_ib_unchanged(self):
        old = (ROOT / '2026-09-12-ab02-anchor8192/case-0.log').read_text()
        ib = lambda text: re.findall(r'ib\[\d+\]=0x[0-9a-f]+', text)
        self.assertEqual(len(ib(old)), 256)
        for folder in ('baseline-01','index16384','index16385','index16386'):
            self.assertEqual(ib(old), ib(self.log(folder, 'case-0')))

    def test_reference_and_predictions(self):
        ref = ROOT / (PREFIX + 'reference-01/capture')
        name = 'cs-001-map-009-h10-va100040000.bin'
        before = (ROOT / '2026-09-12-ab16383-reference-01/capture' / name).read_bytes()
        after = (ref / name).read_bytes()
        self.assertEqual(len(after), 65536)
        self.assertEqual([i for i in range(len(after)) if before[i] != after[i]], [0x1c,0x1d,0x1e])
        self.assertEqual(struct.unpack_from('<I', after, 0x1c)[0], 0x10000)
        for index in (16384,16385,16386):
            generated = (ROOT / (PREFIX + f'index{index}/generated.bin')).read_bytes()
            expected = bytearray(after)
            struct.pack_into('<I', expected, 0x1c, index*4)
            self.assertEqual(generated, expected)
            self.assertIn('native_capture_files_opened=0', self.log(f'index{index}', 'emit'))
        text = self.log('reference-01','reference')
        self.assertIn('vkWaitForFences(device,1,&fence,VK_TRUE,2000000000) result=0', text)
        self.assertIn('readback=13579be0 expected=13579be0 mismatches=0', text)

    def test_all_reference_maps_resource_delta(self):
        olddir = ROOT / '2026-09-12-ab16383-reference-01/capture'
        newdir = ROOT / (PREFIX + 'reference-01/capture')
        key = lambda f: int(re.search(r'-map-(\d+)-', f.name)[1])
        old = {key(f): f.read_bytes() for f in olddir.glob('*.bin')}
        new = {key(f): f.read_bytes() for f in newdir.glob('*.bin')}
        self.assertEqual(set(old), set(range(14)))
        self.assertEqual(set(new), set(old))
        for k in set(old) - {8,9,10}:
            self.assertEqual(old[k], new[k], f'map{k} payload')
        descriptor = bytearray(old[10])
        struct.pack_into('<I', descriptor, 8, 131072)
        self.assertEqual(descriptor, new[10])
        data = bytearray(struct.pack('<I', 0xcafedead)*32768)
        struct.pack_into('<I', data, 0x10000, 0x13579bdf)
        self.assertEqual(data, new[8])
        report = ROOT / '2026-09-14-ab-resource128-01'
        a = json.loads((report/'index1-manifest.json').read_text())['ibs']
        b = json.loads((report/'index2-manifest.json').read_text())['ibs']
        self.assertEqual([(ib['size'],ib['bytes']) for ib in a], [(ib['size'],ib['bytes']) for ib in b])
        self.assertEqual([ib['va'] for ib in a], ['0x30002a000','0x300090000'])
        self.assertEqual([ib['va'] for ib in b], ['0x30002a000','0x3000a0000'])

    def test_push66_regression(self):
        text = self.log('push66','run')
        for path in (0,1):
            for case, value in enumerate(('13579c21','2468ad22','00000041','cafedead')):
                self.assertIn(f'NIR_TEST_RESULT path={path} case={case} rc=0 pass=1 readback={value} fence=1', text)
        self.assertEqual(text.count('fault_count=0'), 16)
        self.assertEqual(text.count('bad_guards=0'), 8)
        self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'), 16)
        self.assertIn('nir_gpu_comparison=PASS', text)

    def test_dmesg_denials_preserved(self):
        for folder in ('baseline-01','reference-01','index16384','index16385','index16386','reg0','reg1','reg2'):
            self.assertIn('Permission denied', self.log(folder,'after-dmesg',1))
            self.log(folder,'after-logcat')
        self.assertIn('Permission denied', self.log('push66','dmesg-after',1))
        self.log('push66','logcat-after')


if __name__ == '__main__':
    unittest.main()
