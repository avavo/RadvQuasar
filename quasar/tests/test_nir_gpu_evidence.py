"""Offline audit of real-device NIR submits, distinct from frontend host tests."""
import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
DEVICE = ROOT / 'data/devices/SM-S926B'


class NirGpuEvidence(unittest.TestCase):
    def test_captured_run_integrity(self):
        for suffix in ('01', '02', '03', '04'):
            folder = DEVICE / f'2026-09-08-nir-gpu-{suffix}'
            meta = json.loads((folder / 'run.json').read_text(encoding='utf-8-sig'))
            self.assertEqual(meta['exitCode'], 0)
            self.assertEqual(hashlib.sha256((folder / 'run.log').read_bytes()).hexdigest().upper(), meta['logSha256'])

    def test_nir_lowering_and_encoder_parity(self):
        for suffix, literal in (('01', '00000001'), ('02', '00000002'), ('03', '00000042'), ('04', '12345678')):
            text = (DEVICE / f'2026-09-08-nir-gpu-{suffix}/run.log').read_text()
            self.assertIn('=== Mesa 24.3.4 spirv_to_nir: raw NIR ===', text)
            self.assertIn('@vulkan_resource_index', text)
            self.assertIn(f'XCLIPSE_IR push_u32(offset=0) + 0x{literal}', text)
            self.assertIn('equivalent_ir_and_program=1 native_capture_files_opened=0', text)
            self.assertIn('nir_gpu_comparison=PASS', text)

    def test_fence_guards_and_contexts(self):
        for suffix in ('01', '02', '03', '04'):
            text = (DEVICE / f'2026-09-08-nir-gpu-{suffix}/run.log').read_text()
            self.assertEqual(text.count('op=CS_SUBMIT request=0xc0186444 raw=0 errno=0'), 8)
            self.assertEqual(text.count('op=WAIT_CS request=0xc0206449 raw=0 errno=0'), 8)
            self.assertEqual(text.count('fence=1\n'), 8)
            self.assertEqual(text.count('changed_words=1 bad_guards=0'), 6)
            self.assertEqual(text.count('changed_words=0 bad_guards=0'), 2)
            self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'), 16)
            self.assertEqual(text.count('fault_count=0'), 16)
            self.assertNotIn('raw=-1', text)

    def test_uint32_values_and_wrap(self):
        for suffix, outputs in (('01', ('13579be0', '2468ace1', '00000000', 'cafedead')),
                                ('02', ('13579be1', '2468ace2', '00000001', 'cafedead')),
                                ('03', ('13579c21', '2468ad22', '00000041', 'cafedead')),
                                ('04', ('258bf257', '369d0358', '12345677', 'cafedead'))):
            text = (DEVICE / f'2026-09-08-nir-gpu-{suffix}/run.log').read_text()
            for path in range(2):
                for case, value in enumerate(outputs):
                    self.assertIn(f'NIR_TEST_RESULT path={path} case={case} rc=0 pass=1 readback={value} fence=1', text)

    def test_transport_failure_is_not_hidden(self):
        folder = DEVICE / '2026-09-08-nir-gpu-02'
        failed = json.loads((folder / 'logcat-after.json').read_text(encoding='utf-8-sig'))
        recovery = json.loads((folder / 'recovery-logcat.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(failed['exitCode'], 255)
        self.assertEqual(recovery['exitCode'], 0)
        self.assertIn('Permission denied', (folder / 'recovery-dmesg.log').read_text())


if __name__ == '__main__':
    unittest.main()
