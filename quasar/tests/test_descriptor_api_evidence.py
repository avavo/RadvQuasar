import json
import pathlib
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[2]
REPORT = ROOT / "data/devices/SM-S926B/2026-09-07-descriptor-api-02"


class DescriptorApiEvidence(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.meta = json.loads((REPORT / "EXPERIMENT.json").read_text(encoding="utf-8"))
        cls.log = (REPORT / "logs/client.log").read_text(encoding="utf-8")

    def test_manifest_and_report(self):
        self.assertEqual(self.meta["experiment"], "descriptor-api-02")
        self.assertFalse(self.meta["split_metadata"])
        self.assertEqual(self.meta["input_descriptor"].split(",")[0],
                         "caller-owned 64KiB array")
        self.assertTrue((REPORT / "RESULTS.md").is_file())

    def test_caller_descriptor_call_is_reached(self):
        self.assertIn("client_call=caller_descriptor submit=1 skip_dispatch=0 caller_descriptor=1", self.log)
        self.assertIn("descriptor_source=caller", self.log)

    def test_caller_descriptor_has_completion_and_effect(self):
        section = self.log[self.log.index("client_call=caller_descriptor"):]
        self.assertIn("op=CS_SUBMIT request=", section)
        self.assertIn("op=WAIT_CS request=", section)
        self.assertIn("readback=0x11223386 expected=0x11223386 changed_words=1 bad_guards=0", section)
        self.assertIn("result=PASS status=0 fence_completed=1 memory_effect_verified=1", section)
        self.assertIn("client_result=caller_descriptor rc=0 status=0", section)
        self.assertIn("fd_closed=1 retirement_deferred=0", section)

    def test_faults_and_raw_errors_are_preserved(self):
        section = self.log[self.log.index("client_call=caller_descriptor"):]
        self.assertIn("fault_count=0", section)
        self.assertIn("cs_called=1 cs_raw=0 cs_errno=0", section)
        self.assertIn("wait_called=1 wait_raw=0 wait_errno=0", section)


if __name__ == "__main__":
    unittest.main()
