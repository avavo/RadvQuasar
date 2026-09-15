import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2] / 'data/devices/SM-S926B'


class Index2Evidence(unittest.TestCase):
    def test_capture_and_generated_program(self):
        captured = (ROOT / '2026-09-08-index2-reference-01/capture/cs-001-map-009-h10-va100040000.bin').read_bytes()
        old = (ROOT / '2026-09-08-three-steps-01/capture/cs-001-map-009-h10-va100040000.bin').read_bytes()
        self.assertEqual(len(captured), 65536)
        self.assertEqual([i for i in range(0, len(old), 4) if old[i:i+4] != captured[i:i+4]], [0x1c])
        self.assertEqual(captured[0x1c:0x20], bytes.fromhex('080050e0'))
        self.assertEqual(captured, (ROOT / '2026-09-08-index2-host-01/ssbo-index2.bin').read_bytes())

    def test_host(self):
        data = json.loads((ROOT / '2026-09-08-index2-host-01/results.json').read_text())
        self.assertEqual((data['passed'], data['total']), (61, 61))
        for name in ('index3-rejected', 'index2-add2-rejected'):
            self.assertIn('XCLIPSE_NIR_REJECT:', (ROOT / f'2026-09-08-index2-host-01/{name}.stdout.log').read_text())

    def test_gpu_integrity_and_values(self):
        for directory, constant in (('2026-09-08-upstream-reuse-gpu-01', 1),
                                    ('2026-09-08-index2-gpu-01', 1),
                                    ('2026-09-08-index2-gpu-03', 1),
                                    ('2026-09-08-index2-gpu-04', 66)):
            folder = ROOT / directory
            raw = (folder / 'run.log').read_bytes()
            meta = json.loads((folder / 'run.json').read_text(encoding='utf-8-sig'))
            self.assertEqual(meta['exitCode'], 0)
            self.assertEqual(hashlib.sha256(raw).hexdigest().upper(), meta['logSha256'])
            text = raw.decode()
            for path in (0, 1):
                for case, value in enumerate((0x13579bdf+constant, 0x2468ace0+constant, constant-1, 0xcafedead)):
                    self.assertIn(f'NIR_TEST_RESULT path={path} case={case} rc=0 pass=1 readback={value:08x} fence=1', text)
            for op in ('CS_SUBMIT request=0xc0186444', 'WAIT_CS request=0xc0206449'):
                self.assertEqual(text.count(f'op={op} raw=0 errno=0'), 8)
            self.assertEqual(text.count('fault_count=0'), 16)
            self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'), 16)
            self.assertEqual(text.count('changed_words=1 bad_guards=0'), 6)
            self.assertEqual(text.count('changed_words=0 bad_guards=0'), 2)
            if directory.endswith(('index2-gpu-01', 'index2-gpu-03')):
                self.assertIn('XCLIPSE_IR set0.binding0.u32[2]', text)


if __name__ == '__main__':
    unittest.main()
