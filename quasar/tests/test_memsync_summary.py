import importlib.util
import tempfile
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location("memsync", Path(__file__).parents[1] / "scripts/memsync.py")
memsync = importlib.util.module_from_spec(spec)
spec.loader.exec_module(memsync)

SAMPLES = """SAMPLER_BEGIN realtime=1000.0 uptime=1.0 interval=1 duration=10 match=x
TICK n=1 realtime=1000.0 uptime=1.0 MemAvailable=6000000 SwapFree=3000000 psi_mem=some,avg10=0.50,avg60=0.1 sgpu_total=100 gpu_info=GHG_S:0,GPF_S:0,GTO_S:0,
PROC n=1 realtime=1000.0 pid=77 Name=Cuphead.exe VmRSS=1000 VmSize=9000 VmSwap=0 Threads=10 oom_adj=0 sgpu_mem_info=1000 sgpu_summary=[TOTAL 1 contexts, 10 buffers, 1000 bytes, 1000 bytes populated]
TICK n=2 realtime=1060.0 uptime=61.0 MemAvailable=5000000 SwapFree=2900000 psi_mem=some,avg10=12.00,avg60=1 sgpu_total=200 gpu_info=GHG_S:0,GPF_S:0,GTO_S:1,
PROC n=2 realtime=1060.0 pid=77 Name=Cuphead.exe VmRSS=2000 VmSize=9000 VmSwap=10 Threads=10 oom_adj=0 sgpu_mem_info=3000 sgpu_summary=[TOTAL 1 contexts, 12 buffers, 3000 bytes, 1000 bytes populated]
TICK n=3 realtime=1120.0 uptime=121.0 MemAvailable=5500000 SwapFree=2900000 psi_mem=some,avg10=1.00,avg60=1 sgpu_total=200 gpu_info=GHG_S:0,GPF_S:0,GTO_S:1,
PROC n=3 realtime=1120.0 pid=77 Name=Cuphead.exe VmRSS=3000 VmSize=9000 VmSwap=10 Threads=10 oom_adj=0 sgpu_mem_info=5000 sgpu_summary=[TOTAL 1 contexts, 14 buffers, 5000 bytes, 5000 bytes populated]
"""

LOGCAT = """10-02 10:00:00.000  77  80 E QUASAR_DIAG: READY version=diag3 baseline=0019 pid=77 capacity=2048 life_capacity=4096 realtime_s=1 mono_ns=1 file=/x/quasar-diag3-77.log
10-02 10:00:01.000  77  81 I QUASAR_DIAG: STAT_BO pid=77 mono_ns=60000000000 alloc=1/1-0/0 import=0/0-0/0 userptr=0/0-0/0 virtual=0/0-0/0 live=10 live_bytes=1000 va_live=1000 va_high=1000 va32_live=0 va32_high=0 va_max_end=0x1 destroy_pending=0 destroy_ref_pending=0 va_reuse_pending=0 cs=5
10-02 10:01:01.000  77  81 I QUASAR_DIAG: STAT_BO pid=77 mono_ns=120000000000 alloc=1/1-0/0 import=0/0-0/0 userptr=0/0-0/0 virtual=0/0-0/0 live=12 live_bytes=3000 va_live=3000 va_high=3000 va32_live=0 va32_high=0 va_max_end=0x1 destroy_pending=4 destroy_ref_pending=1 va_reuse_pending=0 cs=9
10-02 10:02:01.000  77  81 I QUASAR_DIAG: STAT_BO pid=77 mono_ns=180000000000 alloc=1/1-0/0 import=0/0-0/0 userptr=0/0-0/0 virtual=0/0-0/0 live=14 live_bytes=5000 va_live=5000 va_high=5000 va32_live=0 va32_high=0 va_max_end=0x1 destroy_pending=4 destroy_ref_pending=1 va_reuse_pending=0 cs=12
10-02 10:01:01.000  77  81 I QUASAR_DIAG: STAT_RING pid=77 ctx=1 ip=0 ring=0 submits=9 last_seq=9 done=8 done_source=user_fence inflight=1 oldest_pending_ms=4100
10-02 10:01:02.000  77  80 E QUASAR_DIAG: FAULT number=1 pid=77 mono_ns=1 event=sync.materialize result=-62 errno=62 reason=fd=5 handle=10
10-02 10:01:02.000  77  80 E QUASAR_DIAG: FORENSIC_WAIT pid=77 seq=9 handle=49 point=0 dep_fence=pending(ret=-62/0) at_submit=[last=vk.import_sync_file value=0 result=0 age_ms=3 ops=9] handle_now=unmaterialized now=[last=vk.reset]
10-02 10:01:09.000  77  90 E QUASAR_DIAG: POSTMORTEM_RESET pid=77 t_ms=6000 ctx=1 flags=0x5 RESET GUILTY
10-02 10:01:09.000  77  90 E QUASAR_DIAG: GPU_PAGE_FAULT pid=77 tag=postmortem addr=0x1234 freed:id=3,kind=alloc,va=0x1000,size=4096,freed_ms_ago=12
10-02 10:01:09.000  77  90 E QUASAR_DIAG: POSTMORTEM_END pid=77 ip=0 ring=0 seq=9 completed_after_ms=-1 last_wait_cs=busy reset_flags=0x5
10-02 10:01:10.000 500 500 W DxvkError: VK_ERROR_DEVICE_LOST
"""


class MemsyncSummary(unittest.TestCase):
    def capture(self):
        directory = tempfile.TemporaryDirectory(prefix="quasar-memsync-test-")
        root = Path(directory.name)
        (root / "device").mkdir()
        (root / "device" / "samples.txt").write_text(SAMPLES, encoding="utf-8")
        (root / "logcat-all.txt").write_text(LOGCAT, encoding="utf-8")
        return directory, memsync.summarize(root)["report"]

    def test_process_series_and_swap(self):
        directory, report = self.capture()
        with directory:
            proc = report["processes"]["77"]
            self.assertEqual(proc["samples"], 3)
            self.assertEqual(proc["sgpu_swapped_out_count"], 1)
            self.assertAlmostEqual(proc["rss_slope_kB_per_min"], 1000.0)
            self.assertEqual(report["system"]["psi_mem_avg10"]["max"], 12.0)
            self.assertEqual(len(report["system"]["gpu_info_values"]), 2)

    def test_driver_counters(self):
        directory, report = self.capture()
        with directory:
            driver = report["driver"]["77"]
            self.assertEqual(driver["stat_samples"], 3)
            self.assertEqual(driver["destroy_ref_pending_last"], "1")
            self.assertEqual(driver["max_oldest_pending_ms"], 4100)
            self.assertAlmostEqual(driver["bo_live_slope_bytes_per_min"], 2000.0)

    def test_hints_are_evidence_only(self):
        directory, report = self.capture()
        with directory:
            hints = " | ".join(report["hints"])
            self.assertIn("unsignaled dependency", hints)
            self.assertIn("GUILTY", hints)
            self.assertIn("page fault", hints)
            self.assertIn("unpopulated", hints)
            self.assertIn("BO destroyed while referenced", hints)
            self.assertNotIn("late completion", hints)
            self.assertEqual(len(report["logcat"]["device_lost"]), 1)
            self.assertEqual(len(report["diag"]["faults"]), 1)


if __name__ == "__main__":
    unittest.main()
