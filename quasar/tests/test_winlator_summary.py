import importlib.util
import tempfile
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location("winlator_summary", Path(__file__).parents[1] / "scripts/summarize-winlator-log.py")
summary = importlib.util.module_from_spec(spec)
spec.loader.exec_module(summary)


def line(time, pid, message):
    return f"10-01 {time} {pid} 99 I System.out: {message}\n"


class WinlatorSummary(unittest.TestCase):
    def parse(self, text):
        with tempfile.TemporaryDirectory(prefix="quasar-winlator-summary-") as directory:
            path = Path(directory) / "guest.log"
            path.write_text(text, encoding="utf-8")
            return summary.summarize(path)

    def test_fault_and_time(self):
        report = self.parse(line("21:00:00.000", 12, "info:  Game: gta_sa.exe") +
                            line("21:00:01.000", 12, "info:  Device : Wrapper(Quasar MAGELLAN Mesa 26.3.0-devel)") +
                            line("21:00:02.000", 12, "info:  Device reset") +
                            line("21:00:12.000", 12, "err: Command submission failed: VK_ERROR_DEVICE_LOST"))
        session = report["sessions"][0]
        self.assertEqual(session["status"], "DEVICE_LOST")
        self.assertEqual(session["reset_to_loss_seconds"], 10)

    def test_elapsed_leap_day_and_year_boundary(self):
        self.assertEqual(summary.elapsed("02-28 23:59:59.500", "02-29 00:00:00.500"), 1)
        self.assertEqual(summary.elapsed("12-31 23:59:59.500", "01-01 00:00:00.500"), 1)
        self.assertEqual(summary.elapsed("10-01 12:00:01.000", "10-01 12:00:00.000"), -1)

    def test_stock_identity_overrides_ui_selection(self):
        report = self.parse(line("21:00:00.000", 12, "/adrenotools/Quasar-v0.1.8-0018/vulkan.quasar.so") +
                            line("21:00:01.000", 12, "info: Game: Cuphead.exe") +
                            line("21:00:02.000", 12, "info: Device : Wrapper(Samsung Xclipse 940)"))
        session = report["sessions"][0]
        self.assertEqual(session["backend"], "SAMSUNG")
        self.assertEqual(session["custom_package_seen"], "Quasar-v0.1.8-0018")
        self.assertEqual(session["status"], "NO_DEVICE_LOSS_OBSERVED")

    def test_private_environment_is_not_published(self):
        report = self.parse(line("21:00:00.000", 12, "Env Vars: SECRET=password WRAPPER_RESOURCE_TYPE=auto, WRAPPER_EMULATE_BCN=3, DXVK_LOG_LEVEL=info}") +
                            line("21:00:01.000", 12, "info: Game: Cuphead.exe"))
        self.assertNotIn("SECRET", str(report))
        self.assertNotIn("password", str(report))
        self.assertEqual(report["sessions"][0]["env_whitelist"]["WRAPPER_RESOURCE_TYPE"], "auto")

    def test_repeated_loss_is_one_first_failure(self):
        report = self.parse(line("21:00:00.000", 12, "info: Game: Cuphead.exe") +
                            line("21:00:01.000", 12, "VK_ERROR_DEVICE_LOST") +
                            line("21:00:02.000", 12, "VK_ERROR_DEVICE_LOST"))
        session = report["sessions"][0]
        self.assertEqual(session["device_loss_count"], 2)
        self.assertEqual(session["first_device_loss"]["time"], "10-01 21:00:01.000")

    def test_older_crash_not_assigned_to_game(self):
        report = self.parse(line("20:00:00.000", 34, "Fatal signal 11 (SIGSEGV)") +
                            line("21:00:00.000", 12, "info: Game: Cuphead.exe"))
        self.assertEqual(report["other_app_crashes"][0]["pid"], 34)
        self.assertIsNone(report["sessions"][0]["first_device_loss"])

    def test_two_launches_same_pid(self):
        report = self.parse(line("21:00:00.000", 12, "info: Game: Cuphead.exe") +
                            line("21:00:01.000", 12, "VK_ERROR_DEVICE_LOST") +
                            line("21:00:02.000", 12, "info: Game: gta_sa.exe"))
        self.assertEqual(len(report["sessions"]), 2)
        self.assertEqual(report["sessions"][0]["device_loss_count"], 1)
        self.assertEqual(report["sessions"][1]["device_loss_count"], 0)


if __name__ == "__main__":
    unittest.main()
