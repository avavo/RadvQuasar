"""Host tests for the Fuzzy capture helper."""
import importlib.util
from pathlib import Path
import subprocess
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

SCRIPT = Path(__file__).resolve().parents[1] / "scripts" / "capture-fuzzy-crash.py"
SPEC = importlib.util.spec_from_file_location("capture_fuzzy", SCRIPT)
capture = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(capture)


class CaptureTests(unittest.TestCase):
    def test_meminfo(self):
        self.assertEqual(capture.parse_meminfo(
            "MemTotal: 8192000 kB\nMemAvailable: 0 kB\nSwapFree: 17 kB\nOther: 5 kB\n"),
            {"MemTotal": 8192000, "MemAvailable": 0, "SwapFree": 17})

    def test_failed_command_is_recorded(self):
        with patch.object(capture.subprocess, "run", side_effect=FileNotFoundError("adb")):
            result = capture.read_command(["adb"], "get-state")
        self.assertIsNone(result["exit_code"])
        self.assertIn("adb", result["stderr"])

    def test_timeout_is_recorded(self):
        with patch.object(capture.subprocess, "run", side_effect=subprocess.TimeoutExpired("adb", 20)):
            result = capture.read_command(["adb"], "get-state")
        self.assertIsNone(result["exit_code"])
        self.assertTrue(result["stderr"])

    def test_snapshot_keeps_output_and_errors_separate(self):
        def run(command, **kwargs):
            self.assertEqual(command, ["adb", "logcat", "-b", "crash", "-d"])
            kwargs["stdout"].write(b"crash log")
            kwargs["stderr"].write(b"warning")
            return SimpleNamespace(returncode=0)

        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory)
            with patch.object(capture.subprocess, "run", side_effect=run):
                result = capture.save_log_snapshot(["adb"], output, "crash", "-b", "crash", "-d")
            self.assertEqual(result["exit_code"], 0)
            self.assertEqual((output / "crash.txt").read_bytes(), b"crash log")
            self.assertEqual((output / "crash-stderr.txt").read_bytes(), b"warning")

    def test_snapshot_timeout_is_recorded(self):
        with tempfile.TemporaryDirectory() as directory:
            with patch.object(capture.subprocess, "run", side_effect=subprocess.TimeoutExpired("adb", 30)):
                result = capture.save_log_snapshot(["adb"], Path(directory), "crash", "-d")
            self.assertIsNone(result["exit_code"])
            self.assertIn("timed out", result["error"])


if __name__ == "__main__":
    unittest.main()
