import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
GPU = ROOT / 'data/devices/SM-S926B/2026-09-08-nir-copy-gpu-01'
HOST = ROOT / 'data/devices/SM-S926B/2026-09-08-nir-copy-host-01'


class NirCopyEvidence(unittest.TestCase):
    def test_run_integrity(self):
        meta = json.loads((GPU / 'run.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(meta['exitCode'], 0)
        self.assertEqual(hashlib.sha256((GPU / 'run.log').read_bytes()).hexdigest().upper(), meta['logSha256'])

    def test_distinct_spirv_and_identical_program(self):
        text = (GPU / 'run.log').read_text()
        self.assertIn('primary_legacy_rc=-95 gpu_opened=0', text)
        self.assertIn('external_reference_legacy_rc=0 gpu_opened=0', text)
        self.assertIn('equivalent_ir_and_program=1', text)
        inputs = json.loads((GPU / 'inputs.json').read_text(encoding='utf-8-sig'))
        self.assertNotEqual(inputs['spirv']['Hash'], inputs['referenceSpirv']['Hash'])

    def test_execution_and_control(self):
        text = (GPU / 'run.log').read_text()
        for path in range(2):
            for case, value in enumerate(('13579be0', '2468ace1', '00000000', 'cafedead')):
                self.assertIn(f'NIR_TEST_RESULT path={path} case={case} rc=0 pass=1 readback={value} fence=1', text)
        self.assertEqual(text.count('op=CS_SUBMIT request=0xc0186444 raw=0 errno=0'), 8)
        self.assertEqual(text.count('op=WAIT_CS request=0xc0206449 raw=0 errno=0'), 8)
        self.assertEqual(text.count('changed_words=1 bad_guards=0'), 6)
        self.assertEqual(text.count('changed_words=0 bad_guards=0'), 2)
        self.assertEqual(text.count('fault_count=0'), 16)
        self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'), 16)

    def test_wrong_reference_rejected_before_gpu(self):
        text = (HOST / 'unequal.log').read_text()
        self.assertIn('equivalent_ir_and_program=0', text)
        self.assertNotIn('nir_compile=PASS', text)
        self.assertNotIn('NIR_TEST', text)

    def test_host_regression(self):
        results = json.loads((HOST / 'regression/results.json').read_text())
        self.assertEqual((results['passed'], results['total']), (23, 23))


if __name__ == '__main__':
    unittest.main()
