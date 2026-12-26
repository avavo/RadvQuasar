try:
    from ._trace_temp import trace_temp
except ImportError:
    from _trace_temp import trace_temp

import importlib.util
import json
import pathlib
import tempfile
import unittest

SCRIPT = pathlib.Path(__file__).parents[1] / "scripts/analyze-xpc06-scheduling-intelligence.py"
SPEC = importlib.util.spec_from_file_location("xpc06", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


def event(kind, timestamp, job, queue="q0"):
    return {
        "schema": "quasar.xpc05", "version": 1, "event": kind,
        "monotonic_ns": timestamp, "process": "p", "device": "d",
        "queue": queue, "job_id": job,
    }


class SchedulingIntelligenceTests(unittest.TestCase):
    def run_trace(self, events, **kwargs):
        with trace_temp("w+", encoding="utf-8") as stream:
            for item in events:
                stream.write(json.dumps(item) + "\n")
            stream.flush()
            return MODULE.analyze(stream.name, **kwargs)

    def jobs(self, queue, durations, base=0):
        rows = []
        cursor = base
        for index, duration in enumerate(durations):
            job = f"{queue}-{index}"
            rows.extend([event("job_begin", cursor, job, queue),
                         event("job_end", cursor + duration, job, queue)])
            cursor += duration + 10
        return rows

    def test_balanced_queues_do_not_recommend_change(self):
        rows = self.jobs("q0", [10, 10, 10, 10])
        rows += self.jobs("q1", [11, 10, 9, 10])
        result = self.run_trace(rows)
        self.assertFalse(result["errors"])
        self.assertEqual(result["scheduling_assessments"][0]["status"],
                         "no_threshold_exceeded")

    def test_imbalance_is_advisory_and_low_confidence(self):
        rows = self.jobs("q0", [100] * 4)
        rows += self.jobs("q1", [10] * 4)
        result = self.run_trace(rows)
        assessment = result["scheduling_assessments"][0]
        self.assertEqual(assessment["status"], "possible_host_observed_imbalance")
        self.assertEqual(assessment["confidence"], "low")
        self.assertIn("Review workload routing", assessment["recommendation"])

    def test_insufficient_samples_never_recommend_policy_change(self):
        rows = self.jobs("q0", [100])
        rows += self.jobs("q1", [10])
        result = self.run_trace(rows, min_jobs=4)
        self.assertEqual(result["scheduling_assessments"][0]["status"],
                         "insufficient_evidence")

    def test_single_queue_is_insufficient(self):
        result = self.run_trace(self.jobs("q0", [10, 10, 10, 10]))
        self.assertEqual(result["scheduling_assessments"][0]["status"],
                         "insufficient_evidence")

    def test_malformed_and_orphan_events_reported(self):
        rows = [event("job_end", 10, "orphan")]
        result = self.run_trace(rows)
        self.assertTrue(any("orphan" in error for error in result["errors"]))

    def test_transition_counts_are_not_utilization(self):
        result = self.run_trace([
            event("queue_busy", 10, "x"), event("queue_idle", 20, "x")
        ])
        self.assertNotIn("gpu_utilization", result)
        self.assertEqual(result["queues"]["p/d/q0"]["transition_counts"],
                         {"idle": 1, "busy": 1})

    def test_invalid_threshold_rejected(self):
        with self.assertRaises(ValueError):
            self.run_trace([], imbalance_ratio=1.0)

    def test_xpc05_schema_is_required(self):
        row = event("job_begin", 1, "j")
        row["schema"] = "wrong"
        result = self.run_trace([row])
        self.assertTrue(any("unsupported schema" in error for error in result["errors"]))


if __name__ == "__main__":
    unittest.main()
