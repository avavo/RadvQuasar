import importlib.util
import tempfile
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location("diag_summary", Path(__file__).parents[1] / "scripts/summarize-gta-diag.py")
summary = importlib.util.module_from_spec(spec)
spec.loader.exec_module(summary)


class DiagnosticSummary(unittest.TestCase):
    def parse(self, text):
        with tempfile.TemporaryDirectory(prefix="quasar-diag-test-") as directory:
            path = Path(directory) / "capture.log"
            path.write_text(text, encoding="utf-8")
            return summary.summarize([path])

    def test_native_and_stderr_deduplicate(self):
        report = self.parse("E QUASAR_DIAG: FAULT number=1 pid=12 event=sync.wait result=-1 errno=5\n"
                            "I System.out: QUASAR_DIAG FAULT number=1 pid=12 event=sync.wait result=-1 errno=5\n")
        self.assertEqual(report["status"], "FAULT_CAPTURED")
        self.assertEqual(len(report["fault_markers"]), 1)

    def test_environment_not_published(self):
        report = self.parse("Env Vars (Final Guest): SECRET=password DXVK_CONFIG=anything\n"
                            "E QUASAR_DIAG: READY version=diag1 baseline=0018 pid=12 capacity=256\n")
        self.assertEqual(report["status"], "READY_ONLY")
        self.assertNotIn("SECRET", str(report))

    def test_old_driver_does_not_become_diag(self):
        report = self.parse("info: Presenter: Got VK_ERROR_DEVICE_LOST\n")
        self.assertEqual(report["status"], "NO_DIAG_MARKERS")
        self.assertEqual(len(report["first_fault_per_process"]), 0)

    def test_first_faults_are_separate_per_process(self):
        report = self.parse("QUASAR_DIAG FAULT number=1 pid=12 event=sync.wait result=-1 errno=5\n"
                            "QUASAR_DIAG FAULT number=2 pid=12 event=vk.queue.lost result=-4 errno=5\n"
                            "QUASAR_DIAG FAULT number=1 pid=34 event=winsys.cs.submit result=-5 errno=5\n")
        self.assertEqual(len(report["first_fault_per_process"]), 2)
        self.assertEqual(len(report["fault_markers"]), 3)

    def test_partial_history_does_not_imply_ready(self):
        report = self.parse("QUASAR_DIAG EVENT pid=12 seq=1 mono_ns=123 tid=56 ioctl.cs.begin fd=3\n")
        self.assertEqual(report["status"], "TRACE_INCOMPLETE")
        self.assertEqual(report["history_event_count"], 1)
        self.assertEqual(report["ready_markers"], [])

    def test_unrelated_ready_is_not_diagnostic(self):
        report = self.parse("OtherLogger READY version=diag1 unrelated=1\n")
        self.assertEqual(report["status"], "NO_DIAG_MARKERS")

    def test_diag2_baseline_and_no_prefix_match(self):
        report = self.parse("QUASAR_DIAG READY version=diag2 baseline=0019 pid=12 capacity=256\n"
                            "QUASAR_DIAG READY version=diag20 baseline=anything\n")
        self.assertEqual(report["ready_markers"], ["READY version=diag2 baseline=0019 pid=12 capacity=256"])

    def test_current_memsync_versions(self):
        for version in ("diag3", "diag4-uf0", "diag4-uf1", "diag5-prolog", "diag6-hang", "diag7-split"):
            report = self.parse(f"QUASAR_DIAG READY version={version} baseline=0022 pid=12 capacity=2048\n")
            self.assertEqual(report["status"], "READY_ONLY")
        for version in ("diag30", "diag5-prolog-extra", "diag4-uf2", "diag7-split-extra"):
            report = self.parse(f"QUASAR_DIAG READY version={version} baseline=0022 pid=12 capacity=2048\n")
            self.assertEqual(report["status"], "NO_DIAG_MARKERS")

    def test_cuphead_visual_versions(self):
        for version in ("diag6-visual1", "diag6-visual2", "diag6-visual3"):
            report = self.parse(f"QUASAR_DIAG READY version={version} baseline=0022 pid=12 capacity=2048\n")
            self.assertEqual(report["status"], "READY_ONLY")

    def test_cuphead_visual_versions_are_exact(self):
        for version in ("diag6-visual20", "diag6-visual1-extra", "diag6-visual30", "diag6-visual4"):
            report = self.parse(f"QUASAR_DIAG READY version={version} baseline=0022 pid=12 capacity=2048\n")
            self.assertEqual(report["status"], "NO_DIAG_MARKERS")


if __name__ == "__main__":
    unittest.main()
