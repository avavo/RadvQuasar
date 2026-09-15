import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2] / 'data/devices/SM-S926B'
HOST = ROOT / '2026-09-08-nir-ssbo-host-01'


class NirSsboEvidence(unittest.TestCase):
    def test_host_matrix(self):
        r = json.loads((HOST / 'results.json').read_text())
        self.assertEqual((r['passed'], r['total']), (34, 34))
        self.assertFalse(r['gpu_tested'])
        for name in ('ssbo-index1', 'ssbo-index-dynamic', 'ssbo-add64', 'ssbo-multiple-loads'):
            self.assertIn('XCLIPSE_NIR_REJECT:', (HOST / f'{name}.stdout.log').read_text())

    def test_semantic_reference_not_byte_equality(self):
        text = (HOST / 'semantic-match.log').read_text()
        self.assertIn('equivalent_ir_and_program=0', text)
        self.assertIn('semantic_reference=PASS mode=ssbo_vs_push programs_identical=0', text)
        bad = (HOST / 'semantic-mismatch.log').read_text()
        self.assertIn('semantic_reference=FAIL', bad)
        self.assertNotIn('nir_compile=PASS', bad)

    def test_gpu_values_and_integrity(self):
        for suffix, c in (('01', 1), ('02', 2), ('03', 1), ('04', 66)):
            folder = ROOT / f'2026-09-08-nir-ssbo-gpu-{suffix}'
            raw = (folder / 'run.log').read_bytes()
            meta = json.loads((folder / 'run.json').read_text(encoding='utf-8-sig'))
            self.assertEqual(meta['exitCode'], 0)
            self.assertEqual(hashlib.sha256(raw).hexdigest().upper(), meta['logSha256'])
            text = raw.decode()
            for path in (0, 1):
                for case, value in enumerate((0x13579bdf+c, 0x2468ace0+c, c-1, 0xcafedead)):
                    self.assertIn(f'NIR_TEST_RESULT path={path} case={case} rc=0 pass=1 readback={value:08x} fence=1', text)
            self.assertIn('nir_gpu_comparison=PASS', text)

    def test_context_and_memory(self):
        for suffix in ('01', '02', '03', '04'):
            text = (ROOT / f'2026-09-08-nir-ssbo-gpu-{suffix}/run.log').read_text()
            self.assertEqual(text.count('op=CS_SUBMIT request=0xc0186444 raw=0 errno=0'), 8)
            self.assertEqual(text.count('op=WAIT_CS request=0xc0206449 raw=0 errno=0'), 8)
            self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'), 16)
            self.assertEqual(text.count('fault_count=0'), 16)
            self.assertEqual(text.count('changed_words=1 bad_guards=0'), 6)
            self.assertEqual(text.count('changed_words=0 bad_guards=0'), 2)
            self.assertEqual(text.count('ssbo_input_readback='), 0 if suffix == '04' else 4)

    def test_real_nir_input_and_modes(self):
        for suffix in ('01', '02', '03'):
            text = (ROOT / f'2026-09-08-nir-ssbo-gpu-{suffix}/run.log').read_text()
            self.assertIn('XCLIPSE_IR set0.binding0.u32[0]', text)
            self.assertIn('primary_legacy_rc=-95', text)
            self.assertIn('semantic_reference=PASS', text)
            self.assertIn('calling_convention=descriptor_ud2_rsrc2_6', text)
        text = (ROOT / '2026-09-08-nir-ssbo-gpu-04/run.log').read_text()
        self.assertIn('XCLIPSE_IR push_u32(offset=0)', text)
        self.assertIn('equivalent_ir_and_program=1', text)


if __name__ == '__main__':
    unittest.main()
