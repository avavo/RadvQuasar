try:
    from ._trace_temp import trace_temp
except ImportError:
    from _trace_temp import trace_temp

import importlib.util
import json
import pathlib
import tempfile
import unittest

SCRIPT = pathlib.Path(__file__).parents[1] / "scripts/analyze-xpc07-frame-pacing.py"
SPEC = importlib.util.spec_from_file_location("xpc07", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


def api(api_name, start, end, obj=7, tid=10):
    return {"api": api_name, "tid": tid, "object": obj, "arg": 0,
            "start_ns": start, "end_ns": end, "result": 0}


class FramePacingTests(unittest.TestCase):
    def analyze_rows(self, rows, **kwargs):
        with trace_temp("w+", encoding="utf-8") as stream:
            stream.write(json.dumps({"header": 1, "pid": 123, "start_ns": 1}) + "\n")
            for row in rows:
                stream.write(json.dumps(row) + "\n")
            stream.flush()
            return MODULE.analyze(stream.name, **kwargs)

    def test_present_intervals_and_fps_equivalent(self):
        rows = [api("QueuePresentKHR", i * 16_666_667, i * 16_666_667 + 1000) for i in range(10)]
        result = self.analyze_rows(rows, target_hz=60)
        present = result["present_queues"]["7"]
        self.assertEqual(present["present_calls"], 10)
        self.assertAlmostEqual(present["mean_interval_fps_equivalent"], 60, places=2)
        self.assertEqual(present["assessment"], "descriptive_only")

    def test_stutter_candidates_are_detected_descriptively(self):
        starts = [0, 10, 20, 30, 80, 90, 100, 110]
        result = self.analyze_rows([api("QueuePresentKHR", t, t + 1) for t in starts], min_presents=6)
        self.assertEqual(result["present_queues"]["7"]["stutter_candidates"], 1)

    def test_insufficient_present_samples_are_flagged(self):
        result = self.analyze_rows([api("QueuePresentKHR", 0, 1), api("QueuePresentKHR", 10, 11)])
        self.assertEqual(result["present_queues"]["7"]["assessment"], "insufficient_evidence")

    def test_api_duration_summary(self):
        result = self.analyze_rows([api("vkWaitForFences", 100, 300)])
        self.assertEqual(result["api_call_duration"]["vkWaitForFences"]["max_ns"], 200)

    def test_gpu_timestamps_are_separate(self):
        gpu = {"gpu": True, "queue": 1, "sample": 0, "cpu_submit_ns": 100,
               "gpu_start": 20, "gpu_end": 30, "period_ns": 2.0, "result": 0}
        result = self.analyze_rows([gpu])
        self.assertEqual(result["gpu_timestamp_interval_ns"]["max_ns"], 20)
        self.assertEqual(result["api_event_count"], 0)

    def test_negative_api_duration_is_rejected(self):
        result = self.analyze_rows([api("QueuePresentKHR", 20, 10)])
        self.assertTrue(any("negative duration" in item for item in result["errors"]))

    def test_missing_header_is_reported(self):
        with trace_temp("w+", encoding="utf-8") as stream:
            stream.write(json.dumps(api("QueuePresentKHR", 1, 2)))
            stream.flush()
            result = MODULE.analyze(stream.name)
        self.assertIn("missing trace header", result["errors"])

    def test_invalid_thresholds_rejected(self):
        with self.assertRaises(ValueError):
            self.analyze_rows([], stutter_ratio=1.0)
        with self.assertRaises(ValueError):
            self.analyze_rows([], target_hz=0)


if __name__ == "__main__":
    unittest.main()
