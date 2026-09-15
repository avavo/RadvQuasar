import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2] / 'data/devices/SM-S926B'
REPORT = ROOT / '2026-09-08-ssbo-encoding-01'


class SsboEncodingEvidence(unittest.TestCase):
    def test_emission_equals_capture(self):
        for c in (1, 2):
            emitted = (REPORT / f'generated-{c}.bin').read_bytes()
            captured = (ROOT / f'2026-09-08-ssboread-reference-0{c}/capture/cs-001-map-009-h10-va100040000.bin').read_bytes()
            self.assertEqual(emitted, captured)

    def test_gpu_results(self):
        for c in (1, 2):
            for case, expected in enumerate((0x13579bdf+c, 0x2468ace0+c, c-1, 0xcafedead)):
                name = 'control1' if (c, case)==(1,3) else f'add{c}-case{case}'
                raw = (REPORT / f'{name}.log').read_bytes()
                meta = json.loads((REPORT / f'{name}.json').read_text(encoding='utf-8-sig'))
                self.assertEqual(meta['exitCode'], 0)
                self.assertEqual(hashlib.sha256(raw).hexdigest().upper(), meta['logSha256'])
                text = raw.decode()
                self.assertIn(f'SSBO_RESULT constant={c} case={case} rc=0 pass=1 fence=1 readback={expected:08x} guards=0', text)
                self.assertIn('native_capture_files_opened=0', text)
                self.assertIn('op=CS_SUBMIT request=0xc0186444 raw=0 errno=0', text)
                self.assertIn('op=WAIT_CS request=0xc0206449 raw=0 errno=0', text)
                self.assertEqual(text.count('fault_count=0'), 2)
                self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'), 2)
                self.assertIn('calling_convention=descriptor_ud2_rsrc2_6', text)

    def test_old_backend_regression(self):
        text = (REPORT / 'push-regression.log').read_text()
        self.assertIn('client_pair=PASS', text)
        self.assertIn('client_result=caller_descriptor rc=0', text)
        self.assertIn('no_dispatch_control=PASS', text)

    def test_encoder_boundaries(self):
        text = (REPORT / 'encoder-unit.log').read_text()
        self.assertIn('ssbo_encoder_boundaries=PASS', text)


if __name__ == '__main__':
    unittest.main()
