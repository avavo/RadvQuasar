import importlib.util
import json
import tempfile
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location("progress", Path(__file__).parents[1] / "scripts/summarize-diag-progress.py")
progress = importlib.util.module_from_spec(spec)
spec.loader.exec_module(progress)


class ProgressTests(unittest.TestCase):
    def report(self, extra="", version="diag6-hang", counter=215):
        log = (f"QUASAR_DIAG READY version={version} pid=123 mono_ns=1 file=/private/secret\n"
               'QUASAR_DIAG STAT_SYS pid=123 mono_ns=1000000000 sgpu_bytes=100 sgpu_populated=100 gpu_info=["GTO_S":"215","GPF_S":"0",]\n'
               'QUASAR_DIAG STAT_RING pid=123 ctx=1 ip=0 ring=0 submits=10 done=10 oldest_pending_ms=0\n'
               'QUASAR_DIAG STAT_RING pid=123 ctx=1 ip=0 ring=0 submits=20 done=19 oldest_pending_ms=1\n'
               f'QUASAR_DIAG STAT_SYS pid=123 mono_ns=3000000000 sgpu_bytes=200 sgpu_populated=200 gpu_info=["GTO_S":"{counter}","GPF_S":"0",]\n' + extra)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "guest.log"
            path.write_text(log, encoding="utf-8")
            return progress.summarize([path], 123)

    def test_progress_is_not_pass(self):
        result = self.report()
        self.assertEqual(result["status"], "PROGRESS_OBSERVED_NO_RECORDED_FAILURE")
        self.assertEqual(result["observed_stat_seconds"], 2)
        self.assertEqual(result["rings"][0]["max_done"], 19)
        self.assertEqual(result["hang_fix_proven"], 0)
        self.assertEqual(result["stability_pass"], 0)

    def test_counter_increase_is_failure(self):
        self.assertEqual(self.report(counter=216)["status"], "FAILURE_OBSERVED")

    def test_fault_is_failure(self):
        self.assertEqual(self.report("QUASAR_DIAG FAULT number=1 pid=123 op=secret\n")["status"], "FAILURE_OBSERVED")

    def test_other_pid_and_env_excluded(self):
        result = self.report('ENV: QUASAR_DIAG FAULT pid=123 op=secret\nQUASAR_DIAG FAULT pid=456 op=secret\n')
        self.assertEqual(result["fault_or_stall_markers"], 0)
        self.assertNotIn("secret", json.dumps(result))
        self.assertNotIn("/private", json.dumps(result))

    def test_duplicate_ring_ignored(self):
        result = self.report('10-02 12:00:00.000 123 123 I QUASAR_DIAG: STAT_RING pid=123 ctx=1 ip=0 ring=0 submits=20 done=19 oldest_pending_ms=1\n')
        self.assertEqual(result["rings"][0]["samples"], 2)

    def test_unknown_banner_not_pass(self):
        self.assertEqual(self.report(version="diag6-hang-secret")["status"], "INSUFFICIENT_CAPTURE")

    def test_queue_available_banner_is_not_fix_proof(self):
        result = self.report(version="diag3-queueavail")
        self.assertEqual(result["status"], "PROGRESS_OBSERVED_NO_RECORDED_FAILURE")
        self.assertEqual(result["hang_fix_proven"], 0)
        self.assertEqual(result["stability_pass"], 0)

    def test_first_timeout_is_failure_even_without_api_fault(self):
        result = self.report("QUASAR_DIAG FIRST_TIMEOUT pid=123 before=215 after=216 globally_shared=1\n",
                             version="rdr2-diag3")
        self.assertEqual(result["status"], "FAILURE_OBSERVED")
        self.assertEqual(result["hang_fix_proven"], 0)


if __name__ == "__main__":
    unittest.main()
