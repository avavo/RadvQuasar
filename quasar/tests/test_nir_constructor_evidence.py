"""Real Mesa constructor, owned programs, hardware and legacy regression."""
import hashlib
import json
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]
DEVICE = ROOT / 'data/devices/SM-S926B'


class NIRConstructorEvidence(unittest.TestCase):
    def log(self, folder, label, code=0):
        raw = (folder / f'{label}.log').read_bytes()
        meta = json.loads((folder / f'{label}.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(meta['exitCode'], code)
        self.assertEqual(meta['logSha256'], hashlib.sha256(raw).hexdigest().upper())
        return raw.decode('utf-8-sig')

    def test_host_and_lifetime(self):
        current = DEVICE / '2026-09-15-nir-constructor-host-01'
        old = DEVICE / '2026-09-15-pipeline-nir-host-01'
        result = json.loads((current / 'results.json').read_text())
        self.assertEqual((result['passed'], result['total']), (76, 76))
        programs = list(current.glob('*.bin'))
        self.assertEqual(len(programs), 12)
        for program in programs:
            self.assertEqual(program.read_bytes(), (old / program.name).read_bytes())
        for name in ('add-66', 'ssbo-read', 'offset-1024'):
            text = (current / f'{name}.stdout.log').read_text()
            self.assertIn('nir_lower_rc=0 gpu_opened=0 nir_destroyed=1', text)
            self.assertIn('constructor=spirv_nir', text)
            self.assertIn('nir_pipeline_destroyed=1 reused_dispatches=0', text)
        unit = (ROOT / 'quasar/build-nir-constructor-unit-20260915-01/unit.log').read_text(encoding='utf-8-sig')
        for marker in ('nir_constructor_test=PASS', 'repeated_success=16',
                       'repeated_lower_reject=16', 'legacy_bytes_equal=1',
                       'source_overwritten=1', 'short_export_unchanged=1', 'resource_reject=3'):
            self.assertIn(marker, unit)

    def test_gpu_constructor_path(self):
        binary = ROOT / 'quasar/build-nir-constructor-android-20260915-01/sgpu-nir-client'
        digest = hashlib.sha256(binary.read_bytes()).hexdigest().upper()
        for name in ('ssbo0', 'ssbo1023', 'ssbo1024', 'ssbo1025', 'push66'):
            folder = DEVICE / f'2026-09-15-nir-constructor-{name}-01'
            text = self.log(folder, 'run')
            self.assertEqual(text.count('nir_frontend_rc=0'), 1)
            self.assertIn('nir_lower_rc=0 gpu_opened=0 nir_destroyed=1', text)
            self.assertIn('nir_pipeline_create rc=0 gpu_opened=0 constructor=spirv_nir', text)
            self.assertIn('nir_pipeline_inputs_overwritten=1', text)
            self.assertIn('nir_pipeline_destroyed=1 reused_dispatches=4', text)
            self.assertEqual(text.count('pipeline_dispatch constant='), 4)
            outputs = ('13579c21', '2468ad22', '00000041', 'cafedead') if name == 'push66' else (
                '13579be0', '2468ace1', '00000000', 'cafedead')
            for path in (0, 1):
                for case, value in enumerate(outputs):
                    self.assertIn(f'NIR_TEST_RESULT path={path} case={case} rc=0 pass=1 '
                                  f'readback={value} fence=1', text)
            self.check_submit(text, 8)
            for n in range(3):
                self.assertIn(f'nir_pipeline_negative case={n} rc=-95 pass=1', text)
            self.assertIn('nir_gpu_comparison=PASS', text)
            inputs = json.loads((folder / 'inputs.json').read_text(encoding='utf-8-sig'))
            self.assertEqual(inputs['binary']['Hash'], digest)

    def check_submit(self, text, count):
        for marker in ('CS_SUBMIT request=0xc0186444 raw=0 errno=0',
                       'WAIT_CS request=0xc0206449 raw=0 errno=0',
                       'wait_union_raw=0x0 status_valid=1', 'bad_guards=0'):
            self.assertEqual(text.count(marker), count)
        for marker in ('fault_count=0', 'hangs=0 reset=0 flags=0x0', 'state2_flags=0x0'):
            self.assertEqual(text.count(marker), count * 2)

    def test_legacy_pipeline_regression(self):
        folder = DEVICE / '2026-09-15-nir-constructor-legacy-01'
        text = self.log(folder, 'run')
        self.check_submit(text, 3)
        for n, value in enumerate(('13579c21', '2468ad22', 'cafedead')):
            self.assertIn(f'pipeline_result={n} rc=0 fence=1 verified={int(n != 2)} '
                          f'readback={value} closed=1', text)
        self.assertIn('pipeline_destroyed=1 result=PASS', text)
        self.assertIn('pipeline_binding_rejected', text)

    def test_diagnostics(self):
        pattern = re.compile(r'(gpu|sgpu|amdgpu|drm|mali|xclipse).*(fault|hang|reset|timeout)|'
                             r'(fault|hang|reset).*(gpu|sgpu|amdgpu|xclipse)', re.I)
        for name in ('ssbo0', 'ssbo1023', 'ssbo1024', 'ssbo1025', 'push66', 'legacy'):
            folder = DEVICE / f'2026-09-15-nir-constructor-{name}-01'
            for phase in ('before', 'after'):
                text = self.log(folder, f'logcat-{phase}')
                matches = [line for line in text.splitlines() if pattern.search(line)]
                # Literal ADB command echo contains "sgpu... timeout 40".
                unexpected = [line for line in matches if not (
                    "adbd service requested 'shell,v2,TERM=dumb,raw:chmod 755 " in line and
                    '/quasar_ctor_legacy_20260915_01/sgpu-pipeline-client && timeout 40 ' in line)]
                self.assertEqual(unexpected, [])
                self.assertIn('Permission denied', self.log(folder, f'dmesg-{phase}', 1))


if __name__ == '__main__':
    unittest.main()
