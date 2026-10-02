import importlib.util
import tempfile
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location("sessions", Path(__file__).parents[1] / "scripts/analyze-memsync-sessions.py")
sessions = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sessions)


class SessionTimeline(unittest.TestCase):
    def analyze(self, samples, markers=""):
        with tempfile.TemporaryDirectory(prefix="quasar-timeline-test-") as directory:
            root = Path(directory)
            (root / "device").mkdir()
            (root / "device/samples.txt").write_text(samples, encoding="utf-8")
            (root / "logcat-all.txt").write_text(markers, encoding="utf-8")
            return sessions.analyze(root)

    def test_hqm_formats_and_missing(self):
        for text in ('GTO_S:7,', '"GTO_S":"7",'):
            self.assertEqual(sessions.counter(text, "GTO_S"), 7)
        self.assertIsNone(sessions.counter('GPF_S:0,', "GTO_S"))

    def test_global_event_not_owned_by_pid_and_counter_reset(self):
        report = self.analyze("""TICK realtime=1000 gpu_info=GTO_S:5,
PROC realtime=1000 pid=77 Name=Cuphead.exe sgpu_mem_info=100
TICK realtime=1001 gpu_info=GTO_S:7,
PROC realtime=1001 pid=77 Name=Cuphead.exe sgpu_mem_info=200
TICK realtime=1002 gpu_info=GTO_S:0,
TICK realtime=1003 gpu_info=GTO_S:1,
""")
        self.assertEqual([e["delta"] for e in report["global_timeout_events"]], [2, 1])
        self.assertEqual(report["global_counter_resets"][0]["delta"], -7)
        self.assertEqual(report["sessions"][0]["global_timeouts_observed"], 2)
        self.assertIn("owner unknown", report["global_timeout_events"][0]["scope"])
        self.assertIsNone(report["sessions"][0]["bo_last"])

    def test_millisecond_clock_rates_dedup_and_private_env_excluded(self):
        markers = """QUASAR_DIAG READY pid=77 version=diag4-uf0 realtime_s=999 mono_ns=0
QUASAR_DIAG STAT_VK pid=77 mono_ns=1000000000 real_ms=1000125
QUASAR_DIAG STAT_BO pid=77 mono_ns=1000000000 alloc=4/400-1/100 live_bytes=300 cs=10
QUASAR_DIAG STAT_BO pid=77 mono_ns=2000000000 alloc=6/600-2/200 live_bytes=400 cs=14
QUASAR_DIAG STAT_BO pid=77 mono_ns=2000000000 alloc=6/600-2/200 live_bytes=400 cs=14
QUASAR_DIAG STALL_CTX pid=77 flags=0x0 reset_query=0
ENV SECRET=do-not-publish
"""
        report = self.analyze("""PROC realtime=1000 pid=77 Name=Cuphead.exe sgpu_mem_info=300
PROC realtime=1002 pid=77 Name=Cuphead.exe sgpu_mem_info=400
""", markers)
        session = report["sessions"][0]
        self.assertAlmostEqual(session["bo_first"]["realtime"], 1000.125)
        self.assertEqual(len(session["bo_stats"]), 2)
        rate = session["rates"][0]
        self.assertEqual(rate["cs_per_s"], 4)
        self.assertEqual(rate["alloc_create_count_per_s"], 2)
        self.assertEqual(rate["alloc_destroy_bytes_per_s"], 100)
        self.assertEqual(rate["live_bytes_delta"], 100)
        self.assertEqual(len(session["stalls"]), 1)
        self.assertNotIn("SECRET", str(report))

    def test_missing_counter_is_unknown_not_zero(self):
        session = self.analyze("""PROC realtime=1000 pid=77 Name=Cuphead.exe
PROC realtime=1002 pid=77 Name=Cuphead.exe
""", """QUASAR_DIAG READY pid=77 realtime_s=1000 mono_ns=0
QUASAR_DIAG STAT_BO pid=77 mono_ns=0 alloc=4/400-1/100
QUASAR_DIAG STAT_BO pid=77 mono_ns=1000000000 cs=10
""")["sessions"][0]
        self.assertIsNone(session["rates"][0]["cs_per_s"])
        self.assertIsNone(session["rates"][0]["alloc_create_count_per_s"])
        self.assertIsNone(session["rates"][0]["live_bytes_delta"])

    def test_pid_match_is_exact_and_explorer_is_not_gameplay(self):
        report = self.analyze("""PROC realtime=1000 pid=77 Name=explorer.exe
PROC realtime=1000 pid=177 Name=Cuphead.exe
""", "QUASAR_DIAG READY pid=77 version=diag3 realtime_s=1000 mono_ns=0\n")
        self.assertEqual([s["pid"] for s in report["sessions"]], ["177"])
        self.assertIsNone(report["sessions"][0]["version"])


if __name__ == "__main__":
    unittest.main()
