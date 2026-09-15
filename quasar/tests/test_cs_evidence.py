"""Audit saved hardware evidence, not a replacement for a device test."""
import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
REPORT = ROOT / 'data/devices/SM-S926B/2026-09-07-cs-01'


class CsEvidence(unittest.TestCase):
    def log(self, name):
        return (REPORT / (name + '.log')).read_text(encoding='utf-8-sig')

    def test_capture_hashes(self):
        records = list(REPORT.glob('*.json'))
        self.assertGreaterEqual(len(records), 10)
        for path in records:
            data = json.loads(path.read_text(encoding='utf-8-sig'))
            digest = hashlib.sha256(path.with_suffix('.log').read_bytes()).hexdigest()
            self.assertEqual(digest, data['logSha256'].lower(), path.name)

    def test_failed_submit_is_preserved(self):
        log = self.log('submit-01')
        for marker in ('raw=-1 errno=125', 'reset=3', 'fault[0]=0x8000000',
                       'result=FAIL status=-125 fence_completed=0 memory_effect_verified=0'):
            self.assertIn(marker, log)

    def test_negative_controls(self):
        for name in ('prepare', 'prepare-exec'):
            log = self.log(name)
            self.assertIn('negative_control=PASS', log)
            self.assertIn('CS_not_called', log)
            self.assertIn('fence_completed=0 memory_effect_verified=0', log)
            self.assertNotIn('op=CS_SUBMIT', log)

    def test_four_hardware_successes(self):
        for name, value in [('submit-02-exec', 'deadbeef'), ('submit-03-value', '13579bdf'),
                            ('submit-04-value', '2468ace0'), ('submit-05-repeat', 'deadbeef')]:
            log = self.log(name)
            for marker in ('va_flags=0xe', 'va_flags=0x6', 'cs_seqno=1',
                           'op=CS_SUBMIT request=0xc0186444 raw=0 errno=0',
                           'op=WAIT_CS request=0xc0206449 raw=0 errno=0',
                           'wait_union_raw=0x0 status_valid=1',
                           f'readback=0x{value} expected=0x{value} changed_words=1 bad_guards=0',
                           'result=PASS status=0 fence_completed=1 memory_effect_verified=1 shader_tested=0'):
                self.assertIn(marker, log, name)
            self.assertEqual(log.count('fault_count=0'), 2)
            self.assertEqual(log.count('hangs=0 reset=0'), 2)
            self.assertEqual(log.count('ib['), 256)

    def test_artifact_hashes(self):
        for suffix in ('01', '02'):
            directory = ROOT / f'archive/radv-xclipse940/build-cs-20260907-{suffix}'
            manifest = json.loads((directory / 'build-manifest.json').read_text(encoding='utf-8-sig'))
            digest = hashlib.sha256((directory / 'sgpu-cs-probe').read_bytes()).hexdigest()
            self.assertEqual(digest, manifest['artifact']['Hash'].lower())
            source = hashlib.sha256((directory / 'sgpu-cs-probe.c').read_bytes()).hexdigest()
            self.assertEqual(source, manifest['inputs'][0]['Hash'].lower())


if __name__ == '__main__':
    unittest.main()
