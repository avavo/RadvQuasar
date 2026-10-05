import importlib.util
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location('bcn_cap', ROOT / 'quasar/scripts/compare-bcn-capability-regression.py')
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class CapabilityRegressionTests(unittest.TestCase):
    def setUp(self):
        self.old_log = '\n'.join(f'CAP fmt={fmt} sampled={int(i < 4)}' for i, fmt in enumerate(MODULE.FORMATS))
        self.new_log = '\n'.join(f'CAP fmt={fmt} sampled=1' for fmt in MODULE.FORMATS)
        self.old = bytes(256 * 96 * 4)
        self.new = bytearray(self.old)

    def result(self):
        return MODULE.compare(self.old, self.new, self.old_log, self.new_log)

    def test_newly_supported_cell_classified_not_oracle_passed(self):
        self.new[128 * 4] = 255
        result = self.result()
        self.assertEqual(result['status'], 'PASS')
        self.assertEqual(result['expanded_changed_cells'], [4])
        self.assertIn('NOT_CHECKED', result['expanded_pixels_oracle'])

    def test_native_difference_fails(self):
        self.new[0] = 1
        self.assertEqual(self.result()['status'], 'FAIL')

    def test_padding_difference_fails(self):
        self.new[(64 * 256 + 128) * 4] = 1
        self.assertEqual(self.result()['status'], 'FAIL')

    def test_missing_cap_rejected(self):
        self.new_log = ''
        with self.assertRaises(ValueError):
            self.result()

    def test_previously_supported_emulated_cell_rejected(self):
        self.old_log = self.old_log.replace('fmt=BC4 sampled=0', 'fmt=BC4 sampled=1')
        with self.assertRaises(ValueError):
            self.result()

    def test_bad_size_rejected(self):
        with self.assertRaises(ValueError):
            MODULE.compare(self.old, self.new[:-1], self.old_log, self.new_log)


if __name__ == '__main__':
    unittest.main()
