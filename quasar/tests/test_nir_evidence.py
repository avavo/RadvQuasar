"""Audit archived offline NIR evidence; never treats host output as GPU evidence."""
import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
REPORT = ROOT / 'data/devices/SM-S926B/2026-09-07-nir-01/host-tests-02'


class NirEvidence(unittest.TestCase):
    def test_host_manifest(self):
        result = json.loads((REPORT / 'results.json').read_text())
        self.assertFalse(result['gpu_tested'])
        self.assertEqual((result['passed'], result['total']), (23, 23))
        self.assertTrue(all(t['pass'] for t in result['tests']))

    def test_fixture_hashes(self):
        result = json.loads((REPORT / 'results.json').read_text())
        for case in result['tests']:
            if 'spv_sha256' in case:
                self.assertEqual(hashlib.sha256((REPORT / (case['name'] + '.spv')).read_bytes()).hexdigest(),
                                 case['spv_sha256'])

    def test_real_nir_and_legacy_parity(self):
        for literal in (1, 2, 64, 65, 66, 305419896):
            text = (REPORT / f'add-{literal}.stdout.log').read_text()
            for marker in ('shader: MESA_SHADER_COMPUTE', '@load_deref', 'iadd',
                           '@vulkan_resource_index', '@load_vulkan_descriptor', '@store_deref',
                           'nir_frontend_rc=0', 'nir_lower_rc=0', 'equivalent_ir_and_program=1',
                           'GPU_execution_tested=0'):
                self.assertIn(marker, text)

    def test_live_unsupported_ops_rejected(self):
        for name in ('multiply', 'ssbo-read', 'barrier', 'branch', 'volatile', 'unknown-literal-67'):
            text = (REPORT / f'{name}.stdout.log').read_text()
            self.assertIn('nir_frontend_rc=0', text)
            self.assertIn('XCLIPSE_NIR_REJECT:', text)
            self.assertNotIn('nir_compile=PASS', text)
            self.assertNotIn('NIR_TEST_RESULT', text)

    def test_copy_path_not_legacy_fallback(self):
        text = (REPORT / 'copy.stdout.log').read_text()
        self.assertIn('UNAVAILABLE_LEGACY_REJECTED', text)
        self.assertIn('nir_compile=PASS', text)
        self.assertIn('nir_lower_rc=0', text)


if __name__ == '__main__':
    unittest.main()
