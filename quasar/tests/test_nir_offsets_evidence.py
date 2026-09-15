import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2] / 'data/devices/SM-S926B'


class NirOffsetsEvidence(unittest.TestCase):
    def test_capture_delta(self):
        name = 'capture/cs-001-map-009-h10-va100040000.bin'
        old = (ROOT / '2026-09-12-index1024-reference-01' / name).read_bytes()
        new = (ROOT / '2026-09-12-index1025-reference-01' / name).read_bytes()
        self.assertEqual(len(new), 65536)
        self.assertEqual([i for i in range(len(new)) if old[i] != new[i]], [0x1c])
        self.assertEqual(new[0x1c:0x20], bytes.fromhex('04100000'))
        self.assertEqual(new, (ROOT / '2026-09-12-offsets-host-01/offset-1025.bin').read_bytes())

    def test_host(self):
        folder = ROOT / '2026-09-12-offsets-host-01'
        result = json.loads((folder / 'results.json').read_text())
        self.assertEqual((result['passed'], result['total']), (76, 76))
        for index in (3, 5, 62, 65, 1022, 1026):
            self.assertIn('XCLIPSE_NIR_REJECT:', (folder / f'offset-reject-{index}.stdout.log').read_text())

    def test_gpu(self):
        for index in (4, 63, 64, 1023, 1024, 1025):
            folder = ROOT / f'2026-09-12-nir-offset{index}-gpu-01'
            raw = (folder / 'run.log').read_bytes()
            meta = json.loads((folder / 'run.json').read_text(encoding='utf-8-sig'))
            self.assertEqual(meta['exitCode'], 0)
            self.assertEqual(hashlib.sha256(raw).hexdigest().upper(), meta['logSha256'])
            text = raw.decode()
            self.assertIn(f'XCLIPSE_IR set0.binding0.u32[{index}]', text)
            for path in (0, 1):
                for case, value in enumerate(('13579be0', '2468ace1', '00000000', 'cafedead')):
                    self.assertIn(f'NIR_TEST_RESULT path={path} case={case} rc=0 pass=1 readback={value} fence=1', text)
            for op in ('CS_SUBMIT request=0xc0186444', 'WAIT_CS request=0xc0206449'):
                self.assertEqual(text.count(f'op={op} raw=0 errno=0'), 8)
            self.assertEqual(text.count('fault_count=0'), 16)
            self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'), 16)
            self.assertEqual(text.count('changed_words=1 bad_guards=0'), 6)
            self.assertEqual(text.count('changed_words=0 bad_guards=0'), 2)


if __name__ == '__main__':
    unittest.main()
