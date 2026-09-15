import hashlib
import json
from pathlib import Path
import struct
import unittest

ROOT = Path(__file__).resolve().parents[2] / 'data/devices/SM-S926B'
NAME = 'cs-001-map-009-h10-va100040000.bin'


class SsboReferenceEvidence(unittest.TestCase):
    def test_capture_integrity_and_results(self):
        for suffix, value in (('01', '13579be0'), ('02', '13579be1')):
            folder = ROOT / f'2026-09-08-ssboread-reference-{suffix}'
            meta = json.loads((folder / 'reference.json').read_text(encoding='utf-8-sig'))
            raw = (folder / 'reference.log').read_bytes()
            self.assertEqual(meta['exitCode'], 0)
            self.assertEqual(hashlib.sha256(raw).hexdigest().upper(), meta['logSha256'])
            text = raw.decode()
            self.assertIn('ssbo_input=13579bdf distinct_push=eca86420', text)
            self.assertIn(f'readback={value} expected={value} mismatches=0 vendor_shader=PASS independent_driver=0', text)
            self.assertIn('vkWaitForFences(device,1,&fence,VK_TRUE,2000000000) result=0', text)

    def test_single_native_delta(self):
        a = (ROOT / '2026-09-08-ssboread-reference-01/capture' / NAME).read_bytes()
        b = (ROOT / '2026-09-08-ssboread-reference-02/capture' / NAME).read_bytes()
        self.assertEqual(len(a), 65536)
        self.assertEqual(len(a), len(b))
        changes = [(i, struct.unpack_from('<I', a, i)[0], struct.unpack_from('<I', b, i)[0])
                   for i in range(0, len(a), 4) if a[i:i+4] != b[i:i+4]]
        self.assertEqual(changes, [(0x28, 0x4a000081, 0x4a000082)])

    def test_resource_convention(self):
        for suffix in ('01', '02'):
            text = (ROOT / f'2026-09-08-ssboread-reference-{suffix}/decoded-ib.log').read_text()
            self.assertIn('SH[2e13]=00000006', text)
            self.assertIn('SH[2e42]=00050000', text)
            self.assertNotIn('SH[2e43]', text)

    def test_wrap(self):
        text = (ROOT / '2026-09-08-ssboread-reference-02/wrap.log').read_text()
        self.assertIn('ssbo_input=ffffffff distinct_push=00000000', text)
        self.assertIn('readback=00000001 expected=00000001 mismatches=0 vendor_shader=PASS independent_driver=0', text)


if __name__ == '__main__':
    unittest.main()
