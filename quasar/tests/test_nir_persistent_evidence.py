"""NIR alias lowering and persistent GPU ownership: immutable device evidence."""
import hashlib
import json
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]
DEVICE = ROOT / 'data/devices/SM-S926B'
REG = ('ssbo0', 'ssbo1023', 'ssbo1024', 'ssbo1025', 'push66')
SEEDS = (('normal', 0x13579bdf), ('different', 0x2468ace0), ('wrap', 0xffffffff))


class NirPersistentEvidence(unittest.TestCase):
    def log(self, name, label='run', code=0):
        directory = DEVICE / f'2026-09-15-nir-persistent-{name}-01'
        raw = (directory / f'{label}.log').read_bytes()
        meta = json.loads((directory / f'{label}.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(meta['exitCode'], code)
        self.assertEqual(meta['logSha256'], hashlib.sha256(raw).hexdigest().upper())
        return raw.decode('utf-8-sig')

    def completion(self, text, count):
        for marker in ('CS_SUBMIT request=0xc0186444 raw=0 errno=0',
                       'WAIT_CS request=0xc0206449 raw=0 errno=0',
                       'wait_union_raw=0x0 status_valid=1', 'bad_guards=0'):
            self.assertEqual(text.count(marker), count)
        states = [line for line in text.splitlines()
                  if line.startswith(('fault_count=', 'hangs=', 'state2_flags='))]
        self.assertTrue(states)
        self.assertFalse([line for line in states if line not in (
            'fault_count=0', 'hangs=0 reset=0 flags=0x0', 'state2_flags=0x0')])

    def test_nir_persistent_gpu(self):
        for name, seed in SEEDS:
            text = self.log(name)
            self.completion(text, 3)
            for marker, count in (('op=CTX_ALLOC ', 1), ('op=GEM_CREATE ', 4),
                                  ('op=VA_MAP ', 4), ('op=BO_LIST_CREATE ', 1),
                                  ('op=BO_LIST_DESTROY ', 1), ('op=GEM_CLOSE ', 4),
                                  ('op=CTX_FREE ', 1), ('output_cpu_writes=0', 3),
                                  ('fault_count=0', 7), ('ssbo_seed index=16', 1)):
                self.assertEqual(text.count(marker), count)
            for marker in ('Mesa 24.3.4 spirv_to_nir: raw NIR', 'Canonical NIR',
                           'nir_lower_rc=0 gpu_opened=0 nir_destroyed=1',
                           'XCLIPSE_IR set0.binding0.u32[16] + 0x00000001 -> set0.binding0.u32[16]',
                           'nir_session_program_equivalent=1 native_capture_files_opened=0',
                           'nir_session_close rc=0 closed=1 deferred=0', 'persistent_gpu=PASS'):
                self.assertIn(marker, text)
            for n in range(3):
                marker = f'nir_session_binding_reject case={n} rc=-95 pass=1'
                self.assertLess(text.index(marker), text.index('op=CTX_ALLOC '))
            self.assertLess(text.index('pipeline_destroyed_before_cs=1'), text.index('CS_SUBMIT request='))
            self.assertGreater(text.index('op=VA_UNMAP'), text.index('nir_session_result step=2'))
            for step, add in enumerate((1, 2, 2)):
                value = (seed + add) & 0xffffffff
                self.assertIn(f'nir_session_result step={step} rc=0 pass=1 readback={value:08x} '
                              f'seqno={step+1} same_resources=1 control={int(step==2)} cpu_feedback=0', text)

    def test_legacy_comparison_regression(self):
        for name in REG:
            text = self.log(f'reg-{name}')
            self.completion(text, 8)
            self.assertEqual(text.count('fault_count=0'), 24)
            self.assertEqual(text.count('no_dispatch_control=PASS'), 2)
            outputs = ('13579c21', '2468ad22', '00000041', 'cafedead') if name == 'push66' else (
                '13579be0', '2468ace1', '00000000', 'cafedead')
            for path in (0, 1):
                for n, output in enumerate(outputs):
                    self.assertIn(f'NIR_TEST_RESULT path={path} case={n} rc=0 pass=1 '
                                  f'readback={output} fence=1', text)
            self.assertIn('nir_gpu_comparison=PASS', text)

    def test_host_equivalence(self):
        current = DEVICE / '2026-09-15-nir-persistent-host-01'
        result = json.loads((current / 'results.json').read_text())
        self.assertEqual((result['passed'], result['total']), (88, 88))
        previous = DEVICE / '2026-09-15-session-host-01'
        self.assertEqual(len(list(current.glob('*.bin'))), 15)
        old = list(previous.glob('*.bin'))
        self.assertEqual(len(old), 12)
        for binary in old:
            self.assertEqual(binary.read_bytes(), (current / binary.name).read_bytes())
        for name in ('inplace-copy', 'inplace-fold'):
            self.assertEqual((current / f'{name}.bin').read_bytes(), (current / 'inplace.bin').read_bytes())
        host = ROOT / 'quasar/build-nir-persistent-session-host-20260915-01/unit.log'
        self.assertIn('nir_session_host=PASS GPU_execution_tested=0', host.read_text(encoding='utf-8-sig'))

    def test_diagnostics_and_binary_provenance(self):
        pattern = re.compile(r'(gpu|sgpu|amdgpu|drm|mali|xclipse).*(fault|hang|reset|timeout)|'
                             r'(fault|hang|reset).*(gpu|sgpu|amdgpu|xclipse)', re.I)
        for name in tuple(n for n, _ in SEEDS) + tuple(f'reg-{n}' for n in REG):
            directory = DEVICE / f'2026-09-15-nir-persistent-{name}-01'
            inputs = json.loads((directory / 'inputs.json').read_text(encoding='utf-8-sig'))
            digest = '1DC5099838414B875991327EACCF6545E76A8BB5433BCA27F392568CB94633FA' if name.startswith('reg-') else (
                '1565816989E6AB222174EFF31D4F40BF3977FE0592D239F9C89080E40B9E44A8')
            self.assertEqual(inputs['binary']['Hash'], digest)
            for phase in ('before', 'after'):
                text = self.log(name, f'logcat-{phase}')
                self.assertFalse(any(pattern.search(line) for line in text.splitlines()))
                self.assertIn('Permission denied', self.log(name, f'dmesg-{phase}', 1))


if __name__ == '__main__':
    unittest.main()
