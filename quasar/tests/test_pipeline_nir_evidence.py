"""Recorded pipeline ownership and NIR/legacy GPU differential checks."""
import hashlib
import json
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]
DEVICE = ROOT / 'data/devices/SM-S926B'


class PipelineNIREvidence(unittest.TestCase):
    def log(self, directory, label, code=0):
        raw = (directory / f'{label}.log').read_bytes()
        meta = json.loads((directory / f'{label}.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(meta['exitCode'], code)
        self.assertEqual(hashlib.sha256(raw).hexdigest().upper(), meta['logSha256'])
        return raw.decode('utf-8-sig')

    def test_host_regression_and_ownership(self):
        current = DEVICE / '2026-09-15-pipeline-nir-host-01'
        old = DEVICE / '2026-09-14-quasar-host-01'
        result = json.loads((current / 'results.json').read_text())
        self.assertEqual((result['passed'], result['total']), (76, 76))
        self.assertFalse(result['gpu_tested'])
        programs = list(current.glob('*.bin'))
        self.assertEqual(len(programs), 12)
        for program in programs:
            self.assertEqual(program.read_bytes(), (old / program.name).read_bytes())
        unit = ROOT / 'quasar/build-pipeline-xir-unit-20260915-01'
        self.assertIn('source_overwritten=1 exact_program=1 rejected_before_submit=3',
                      (unit / 'unit.log').read_text(encoding='utf-8-sig'))

    def test_gpu_reuse_and_rejections(self):
        for name in ('ssbo0', 'ssbo1023', 'ssbo1024', 'ssbo1025', 'push66'):
            directory = DEVICE / f'2026-09-15-pipeline-nir-{name}-01'
            text = self.log(directory, 'run')
            self.assertIn('nir_pipeline_create rc=0 gpu_opened=0', text)
            self.assertIn('nir_pipeline_inputs_overwritten=1', text)
            self.assertIn('nir_pipeline_destroyed=1 reused_dispatches=4', text)
            self.assertEqual(text.count('pipeline_dispatch constant='), 4)
            before = text.split('NIR_TEST path=nir case=0')[0]
            self.assertNotIn('op=CS_SUBMIT', before)
            for n in range(3):
                self.assertIn(f'nir_pipeline_negative case={n} rc=-95 pass=1', before)
            outputs = ('13579c21', '2468ad22', '00000041', 'cafedead') if name == 'push66' else (
                '13579be0', '2468ace1', '00000000', 'cafedead')
            for path in (0, 1):
                for case, value in enumerate(outputs):
                    self.assertIn(f'NIR_TEST_RESULT path={path} case={case} rc=0 pass=1 '
                                  f'readback={value} fence=1', text)
            for marker in ('fault_count=0', 'hangs=0 reset=0 flags=0x0', 'state2_flags=0x0'):
                self.assertEqual(text.count(marker), 16)
            for marker in ('CS_SUBMIT request=0xc0186444 raw=0 errno=0',
                           'WAIT_CS request=0xc0206449 raw=0 errno=0',
                           'wait_union_raw=0x0 status_valid=1', 'bad_guards=0'):
                self.assertEqual(text.count(marker), 8)
            self.assertEqual(text.count('no_dispatch_control=PASS'), 2)
            self.assertIn('nir_gpu_comparison=PASS', text)
            inputs = json.loads((directory / 'inputs.json').read_text(encoding='utf-8-sig'))
            binary = ROOT / 'quasar/build-pipeline-nir-android-20260915-01/sgpu-nir-client'
            self.assertEqual(inputs['binary']['Hash'], hashlib.sha256(binary.read_bytes()).hexdigest().upper())

    def test_available_diagnostics(self):
        pattern = re.compile(r'(gpu|sgpu|amdgpu|drm|mali|xclipse).*(fault|hang|reset|timeout)|'
                             r'(fault|hang|reset).*(gpu|sgpu|amdgpu|xclipse)', re.I)
        for name in ('ssbo0', 'ssbo1023', 'ssbo1024', 'ssbo1025', 'push66'):
            directory = DEVICE / f'2026-09-15-pipeline-nir-{name}-01'
            for phase in ('before', 'after'):
                text = self.log(directory, f'logcat-{phase}')
                self.assertEqual([line for line in text.splitlines() if pattern.search(line)], [])
                self.assertIn('Permission denied', self.log(directory, f'dmesg-{phase}', 1))


if __name__ == '__main__':
    unittest.main()
