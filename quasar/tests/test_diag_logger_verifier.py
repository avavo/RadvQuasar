import importlib.util
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FIXTURES = ROOT / "data/devices/SM-S926B/2026-10-01-gta-diag1-04"
spec = importlib.util.spec_from_file_location("diag_logger_verifier", ROOT / "quasar/scripts/verify-diag-logger.py")
verifier = importlib.util.module_from_spec(spec)
spec.loader.exec_module(verifier)


class LoggerVerifier(unittest.TestCase):
    def verify(self, on=None, off=None, android=None, profile="diag1"):
        with tempfile.TemporaryDirectory(prefix="quasar-diag-verifier-test-") as directory:
            paths = []
            for name, value in (("logger-on.log", on), ("logger-off.log", off), ("logger-logcat.log", android)):
                path = Path(directory) / name
                path.write_text(value if value is not None else (FIXTURES / name).read_text(encoding="utf-8-sig"), encoding="utf-8")
                paths.append(path)
            return verifier.verify(*paths, profile=profile)

    def test_native_evidence_passes(self):
        result = self.verify()
        self.assertEqual(result["status"], "PASS")
        self.assertEqual(result["gpu_tested"], 0)

    def test_missing_event_rejected(self):
        on = (FIXTURES / "logger-on.log").read_text(encoding="utf-8-sig")
        on = "\n".join(line for line in on.splitlines() if " seq=147 " not in line)
        android = (FIXTURES / "logger-logcat.log").read_text(encoding="utf-8-sig")
        android = "\n".join(line for line in android.splitlines() if " seq=147 " not in line)
        with self.assertRaisesRegex(ValueError, "256 ordered events"):
            self.verify(on=on, android=android)

    def test_old_logger_cannot_validate_memsync_profile(self):
        with self.assertRaisesRegex(ValueError, "capacity disagrees"):
            self.verify(profile="memsync")

    def test_invalid_profile_rejected(self):
        with self.assertRaisesRegex(ValueError, "Unknown logger profile"):
            self.verify(profile="anything")

    def test_android_channel_missing_rejected(self):
        with self.assertRaisesRegex(ValueError, "markers differ"):
            self.verify(android="")

    def test_disabled_output_rejected(self):
        off = (FIXTURES / "logger-off.log").read_text(encoding="utf-8-sig")
        with self.assertRaisesRegex(ValueError, "Disabled logger"):
            self.verify(off=off + "\nQUASAR_DIAG unexpected\n")


if __name__ == "__main__":
    unittest.main()
