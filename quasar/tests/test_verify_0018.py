"""Host checks for fail-closed evidence collection; no GPU or Android required."""
import importlib.util
import tempfile
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location(
    "verify_0018", Path(__file__).parents[1] / "scripts/verify-0018-regression.py"
)
verifier = importlib.util.module_from_spec(spec)
spec.loader.exec_module(verifier)


class ExitEvidence(unittest.TestCase):
    def check(self, contents, expected):
        with tempfile.TemporaryDirectory(prefix="quasar-evidence-test-") as directory:
            path = Path(directory) / "exits.txt"
            path.write_text(contents, encoding="utf-8")
            verifier.exits(path, expected)

    def test_exact(self):
        self.check("case quasar exit=0\ncase stock exit=3\n", {"case quasar": 0, "case stock": 3})

    def test_reject_missing(self):
        with self.assertRaises(ValueError):
            self.check("case quasar exit=0\n", {"case quasar": 0, "case stock": 0})

    def test_reject_extra(self):
        with self.assertRaises(ValueError):
            self.check("case quasar exit=0\ncase stock exit=0\n", {"case quasar": 0})

    def test_reject_duplicate(self):
        with self.assertRaises(ValueError):
            self.check("case quasar exit=1\ncase quasar exit=0\n", {"case quasar": 0})

    def test_reject_timeout(self):
        with self.assertRaises(ValueError):
            self.check("case quasar exit=137\n", {"case quasar": 0})

    def test_reject_malformed(self):
        with self.assertRaises(ValueError):
            self.check("case quasar PASS\n", {"case quasar": 0})


if __name__ == "__main__":
    unittest.main()
