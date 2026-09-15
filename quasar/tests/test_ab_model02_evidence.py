import hashlib
import json
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2] / 'data/devices/SM-S926B'


class ABModel02Evidence(unittest.TestCase):
    def log(self, folder, label):
        directory = ROOT / ('2026-09-12-ab02-' + folder)
        raw = (directory / f'{label}.log').read_bytes()
        meta = json.loads((directory / f'{label}.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(meta['exitCode'], 0)
        self.assertEqual(hashlib.sha256(raw).hexdigest().upper(), meta['logSha256'])
        return raw.decode()

    def test_gpu(self):
        for folder in ('pred2047','pred2048','pred8191','anchor8192','relocated8192','reg0','reg1','reg2'):
            for case, value in enumerate(('13579be0','2468ace1','00000000','cafedead')):
                text = self.log(folder, f'case-{case}')
                self.assertIn(f'case={case} rc=0 pass=1 fence=1 readback={value} guards=0', text)
                for op in ('CS_SUBMIT request=0xc0186444','WAIT_CS request=0xc0206449'):
                    self.assertIn(f'op={op} raw=0 errno=0', text)
                self.assertEqual(text.count('fault_count=0'), 2)
                self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'), 2)
                self.assertIn(f'changed_words={0 if case==3 else 1} bad_guards=0', text)
        text = self.log('push66', 'run')
        for path in (0, 1):
            for case, value in enumerate(('13579c21','2468ad22','00000041','cafedead')):
                self.assertIn(f'NIR_TEST_RESULT path={path} case={case} rc=0 pass=1 readback={value} fence=1', text)

    def test_relocation(self):
        a = self.log('anchor8192', 'case-0')
        b = self.log('relocated8192', 'case-0')
        self.assertIn('role=output handle=2 va=0x300080000', a)
        self.assertIn('role=output handle=2 va=0x400180000', b)
        self.assertIn('descriptor=00180000,00000004,00010000,30014fac', b)
        self.assertEqual(re.findall(r'ib\[\d+\]=0x[0-9a-f]+', a),
                         re.findall(r'ib\[\d+\]=0x[0-9a-f]+', b))
        for text in (a, b):
            self.assertIn('addressing_rule=1 byte_offset=32768', text)
            self.assertIn('program_outside_metadata_unchanged=1', text)

    def test_capture(self):
        old = (ROOT / '2026-09-12-index1024-reference-01/capture/cs-001-map-009-h10-va100040000.bin').read_bytes()
        new = (ROOT / '2026-09-12-ab02-reference-01/capture/cs-001-map-009-h10-va100040000.bin').read_bytes()
        self.assertEqual([i for i in range(len(new)) if old[i] != new[i]], [0x1d])
        self.assertEqual(new[0x1c:0x20], bytes.fromhex('00800000'))


if __name__ == '__main__':
    unittest.main()
