"""Persistent BOs, scalar alias prediction and fail-closed session evidence."""
import hashlib
import json
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]
DEVICE = ROOT / 'data/devices/SM-S926B'
SERIES = ('push', 'inplace', 'inplace-different', 'inplace-wrap', 'failure',
          'reg-ssbo0', 'reg-ssbo1023', 'reg-ssbo1024', 'reg-ssbo1025', 'reg-push66')


class SessionEvidence(unittest.TestCase):
    def log(self, name, label='run', code=0):
        directory = DEVICE / f'2026-09-15-session-{name}-01'
        raw = (directory / f'{label}.log').read_bytes()
        meta = json.loads((directory / f'{label}.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(meta['exitCode'], code)
        self.assertEqual(meta['logSha256'], hashlib.sha256(raw).hexdigest().upper())
        return raw.decode('utf-8-sig')

    def fences(self, text, count):
        for marker in ('CS_SUBMIT request=0xc0186444 raw=0 errno=0',
                       'WAIT_CS request=0xc0206449 raw=0 errno=0',
                       'wait_union_raw=0x0 status_valid=1', 'bad_guards=0'):
            self.assertEqual(text.count(marker), count)
        states = [line for line in text.splitlines()
                  if line.startswith(('fault_count=', 'hangs=', 'state2_flags='))]
        self.assertTrue(states)
        self.assertEqual([line for line in states if line not in (
            'fault_count=0', 'hangs=0 reset=0 flags=0x0', 'state2_flags=0x0')], [])

    def test_persistence_and_accumulation(self):
        for name, seed in (('push', 0x13579bdf), ('inplace', 0x13579bdf),
                           ('inplace-different', 0x2468ace0), ('inplace-wrap', 0xffffffff)):
            text = self.log(name)
            self.fences(text, 3)
            for marker, count in (('op=CTX_ALLOC ', 1), ('op=GEM_CREATE ', 4),
                                  ('op=VA_MAP ', 4), ('op=BO_LIST_CREATE ', 1),
                                  ('op=BO_LIST_DESTROY ', 1), ('op=GEM_CLOSE ', 4),
                                  ('op=CTX_FREE ', 1), ('program_source=caller', 1),
                                  ('output_cpu_writes=0', 3), ('fault_count=0', 7)):
                self.assertEqual(text.count(marker), count)
            self.assertGreater(text.index('op=VA_UNMAP'), text.index('persistent_result step=2'))
            for step, add in enumerate((1, 2, 2)):
                value = (seed + add) & 0xffffffff
                self.assertIn(f'persistent_result step={step} rc=0 pass=1 readback={value:08x} '
                              f'seqno={step+1} same_resources=1 control={int(step==2)}', text)
            if name != 'push':
                self.assertIn('mode=inplace cpu_feedback=0', text)
                self.assertIn('inplace_prediction_offset=1c old=e0500000 new=e0500040', text)
                self.assertEqual(text.count('ssbo_seed index=16'), 1)
            self.assertIn('persistent_close rc=0 closed=1 deferred=0', text)
            self.assertIn('persistent_gpu=PASS', text)

    def test_failure_poisoning(self):
        text = self.log('failure')
        self.fences(text, 1)
        self.assertIn('session_invalid_step rc=-22 pass=1 cs_called=0', text)
        self.assertIn('session_intentional_mismatch rc=-5 pass=1 actual=6 expected_wrong=7 fence=1', text)
        self.assertIn('session_poison_rejected rc=-5 pass=1 cs_called=0', text)
        self.assertIn('session_failure_close rc=-5 pass=1 closed=1 deferred=0', text)
        self.assertIn('result=FAIL status=-5', text)
        self.assertIn('session_failure_policy=PASS', text)

    def test_one_shot_regression(self):
        for name in ('ssbo0', 'ssbo1023', 'ssbo1024', 'ssbo1025', 'push66'):
            text = self.log(f'reg-{name}')
            self.fences(text, 8)
            self.assertEqual(text.count('op=CTX_ALLOC '), 8)
            self.assertEqual(text.count('fault_count=0'), 24)
            self.assertEqual(text.count('no_dispatch_control=PASS'), 2)
            outputs = ('13579c21', '2468ad22', '00000041', 'cafedead') if name == 'push66' else (
                '13579be0', '2468ace1', '00000000', 'cafedead')
            for path in (0, 1):
                for n, output in enumerate(outputs):
                    self.assertIn(f'NIR_TEST_RESULT path={path} case={n} rc=0 pass=1 '
                                  f'readback={output} fence=1', text)
            self.assertIn('nir_gpu_comparison=PASS', text)

    def test_host_and_diagnostics(self):
        current = DEVICE / '2026-09-15-session-host-01'
        result = json.loads((current / 'results.json').read_text())
        self.assertEqual((result['passed'], result['total']), (76, 76))
        binaries = list(current.glob('*.bin'))
        self.assertEqual(len(binaries), 12)
        for binary in binaries:
            self.assertEqual(binary.read_bytes(), (DEVICE / '2026-09-15-nir-constructor-host-01' / binary.name).read_bytes())
        pattern = re.compile(r'(gpu|sgpu|amdgpu|drm|mali|xclipse).*(fault|hang|reset|timeout)|'
                             r'(fault|hang|reset).*(gpu|sgpu|amdgpu|xclipse)', re.I)
        for name in SERIES:
            for phase in ('before', 'after'):
                text = self.log(name, f'logcat-{phase}')
                self.assertFalse(any(pattern.search(line) for line in text.splitlines()))
                self.assertIn('Permission denied', self.log(name, f'dmesg-{phase}', 1))


if __name__ == '__main__':
    unittest.main()
