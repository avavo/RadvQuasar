import importlib.util
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "quasar/scripts/xpc08-integration.py"
spec = importlib.util.spec_from_file_location("xpc08_integration", SCRIPT)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

class XPC08IntegrationTests(unittest.TestCase):
    def test_required_modules_exist(self):
        self.assertEqual([], [p for p in module.REQUIRED if not (ROOT / p).is_file()])

    def test_module_matrix_covers_xpc02_to_xpc07(self):
        names = [name for name, _ in module.MODULES]
        self.assertEqual(7, len(names))
        for number in range(1, 8):
            self.assertTrue(any(f"XPC-{number:02d}" in name for name in names))

    def test_preflight_does_not_claim_build_success(self):
        report = module.preflight()
        self.assertEqual("not_run_by_xpc08_integration_validator", report["build_status"])

if __name__ == "__main__":
    unittest.main()
