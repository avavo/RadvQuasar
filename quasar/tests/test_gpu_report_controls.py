import importlib.util
import tempfile
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location("gpu_report_verifier", Path(__file__).resolve().parents[1] / "scripts/verify-gpu-report-controls.py")
verifier = importlib.util.module_from_spec(spec)
spec.loader.exec_module(verifier)


class ReportControls(unittest.TestCase):
    def fixture(self, root):
        def write(name, text):
            path = root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8")
        labels = ("logger-off", "logger-on", "snapshot", "recorder", "vertex", "finite-dependency", "regression")
        write("controls/exits.txt", "".join(f"{label} exit=0\n" for label in labels))
        for label in labels:
            for moment in ("before", "after"):
                write(f"controls/{label}.gpu-{moment}.txt", '"GTO_S":"0","GPF_S":"0"\n')
        for mode in ("static", "library", "dynamic"):
            for alignment in ("aligned", "unaligned"):
                write(f"vertex-auto-trace/{mode}-{alignment}.log", "READY version=diag6-hang baseline=0022\n" +
                      "".join(f"vertex_stall=PASS mode=fixture draws={draws} wrong=0 guard_violations=0 dummy=0 gpu_tested=1 game_tested=0\n" for draws in (1, 512)))
        write("regression/compare.txt", "vertex_regression same=220 diff=0 missing=0 outputs=220 game_tested=0\n")
        write("controls/diag/quasar-diag6-hang-1.log", "GPU_TRACE enabled=1 submit_wait_idle=1 auto_abort_on_hang=1 root_required=0\n"
              "vs.prolog.bind\nFORENSIC_BEGIN\nSTALL_CTX\ndep_fence=pending\nage_ms=100\n")
        write("controls/finite-dependency.log", "stall_probe=PASS target_ms=800\n")
        write("controls/snapshot.log", "Diagnostic snapshot saved successfully gpu_hang=0\nvertex_stall=PASS\n")
        report = "controls/snapshot/radv_dumps_fixture/"
        write(report + "trace.log", "Trace ID: 5\nMain IB begin\nTrace point ID: 1\n")
        write(report + "pipeline.log", "Vertex prolog:\nNIR:\nDISASM:\nAfter lowering to hw instructions:\nDescriptors:\nLLVM not available\n")
        write(report + "registers.log", "GRBM_STATUS\n")
        write(report + "addr_binding_report.log", "binding_type=bind\n")
        write(report + "bo_ranges.log", "please specify RADV_DEBUG=allbos\n")
        for module in ("vs", "ps"):
            (root / (report + module + ".spv")).write_bytes(b"\x03\x02\x23\x07")

    def run_fixture(self, mutation=None):
        with tempfile.TemporaryDirectory(prefix="quasar-report-verifier-") as directory:
            root = Path(directory)
            self.fixture(root)
            if mutation:
                mutation(root)
            return verifier.verify(root)

    def test_valid_fixture_does_not_claim_fix(self):
        result = self.run_fixture()
        self.assertEqual(result["hang_fix_proven"], 0)
        self.assertEqual(result["game_tested"], 0)
        self.assertFalse(result["machine_disassembly_available"])
        self.assertFalse(result["waves_pc_available"])

    def test_new_timeout_rejected(self):
        with self.assertRaisesRegex(ValueError, "counters changed"):
            self.run_fixture(lambda root: (root / "controls/snapshot.gpu-after.txt").write_text('"GTO_S":"1","GPF_S":"0"', encoding="utf-8"))

    def test_hang_not_promoted_to_synthetic_success(self):
        with self.assertRaisesRegex(ValueError, "classified as hang"):
            self.run_fixture(lambda root: (root / "controls/snapshot.log").write_text("Diagnostic snapshot saved successfully gpu_hang=0\nGPU hang detected\nvertex_stall=PASS", encoding="utf-8"))

    def test_underflow_rejected(self):
        def inject(root):
            path = root / "controls/diag/quasar-diag6-hang-1.log"
            path.write_text(path.read_text(encoding="utf-8") + "age_ms=18446744073709\n", encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "underflowed"):
            self.run_fixture(inject)

    def test_missing_shader_artifact_rejected(self):
        with self.assertRaisesRegex(ValueError, "pipeline artifact"):
            self.run_fixture(lambda root: (root / "controls/snapshot/radv_dumps_fixture/pipeline.log").write_text("Vertex prolog:\n", encoding="utf-8"))

    def test_no_gpu_progress_rejected(self):
        with self.assertRaisesRegex(ValueError, "GPU trace"):
            self.run_fixture(lambda root: (root / "controls/snapshot/radv_dumps_fixture/trace.log").write_text("Trace ID: 0\nMain IB begin\nTrace point ID: 1\n", encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
