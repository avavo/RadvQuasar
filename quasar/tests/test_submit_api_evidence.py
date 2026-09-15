import hashlib
import json
import pathlib
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[2]
REPORT = ROOT / "data/devices/SM-S926B/2026-09-07-submit-api-01"
LOGS = REPORT / "logs"


def read_log(name):
    return (LOGS / name).read_text(encoding="utf-8")


class SubmitApiEvidence(unittest.TestCase):
    def test_report_manifest_and_builds(self):
        meta = json.loads((REPORT / "EXPERIMENT.json").read_text(encoding="utf-8"))
        self.assertEqual(meta["experiment"], "submit-api-01")
        self.assertEqual(meta["serial"], "RQCWC05E23D")
        for name in ("build/sgpu-shader-probe", "build/sgpu-submit-client"):
            self.assertTrue((REPORT / name).is_file())
        probe = hashlib.sha256((REPORT / "build/sgpu-shader-probe").read_bytes()).hexdigest().upper()
        client = hashlib.sha256((REPORT / "build/sgpu-submit-client").read_bytes()).hexdigest().upper()
        self.assertEqual(probe, meta["build_probe_sha256"])
        self.assertEqual(client, meta["build_client_sha256"])

    def test_prepare_is_not_execution(self):
        text = read_log("same-process-client.log")
        prepare_end = text.index("client_call=submit_a")
        prepare = text[:prepare_end]
        self.assertIn("client_call=prepare submit=0", prepare)
        self.assertIn("prepared=PASS CS_not_called", prepare)
        self.assertIn("client_result=prepare rc=0 status=0", prepare)
        self.assertNotIn("op=CS_SUBMIT", prepare)

    def test_two_positive_api_submits_have_completion_and_effect(self):
        for name, expected in (("submit-13579bdf.log", "0x13579c21"),
                               ("submit-2468ace0.log", "0x2468ad22")):
            text = read_log(name)
            self.assertIn("op=CS_SUBMIT request=", text)
            self.assertIn("op=WAIT_CS request=", text)
            self.assertIn("raw=0", text)
            self.assertIn(f"readback={expected} expected={expected} changed_words=1 bad_guards=0", text)
            self.assertIn("result=PASS status=0 fence_completed=1 memory_effect_verified=1", text)
            self.assertIn("fd_closed=1 retirement_deferred=0", text)

    def test_negative_control_has_fence_without_memory_effect(self):
        text = read_log("no-dispatch.log")
        self.assertIn("no_dispatch_control=PASS", text)
        self.assertIn("changed_words=0 bad_guards=0", text)
        self.assertIn("result=PASS status=0 fence_completed=1 memory_effect_verified=0", text)

    def test_relocation_and_spirv_call_through_api(self):
        relocated = read_log("submit-relocated.log")
        self.assertIn("bo=1 role=output handle=2 va=0x400180000", relocated)
        self.assertIn("bo=2 role=shader handle=3 va=0x100240000", relocated)
        self.assertIn("bo=3 role=descriptor handle=4 va=0x100150000", relocated)
        self.assertIn("readback=0x0badcb40 expected=0x0badcb40 changed_words=1 bad_guards=0", relocated)
        spirv = read_log("submit-spirv.log")
        self.assertIn("spirv_parse_rc=0 gpu_opened=0", spirv)
        self.assertIn("program_source=spirv constant=66", spirv)
        self.assertIn("readback=0x01020346 expected=0x01020346 changed_words=1 bad_guards=0", spirv)

    def test_same_process_reuses_memory_and_closes_each_call(self):
        text = read_log("same-process-client.log")
        for name in ("prepare", "submit_a", "submit_b", "control"):
            self.assertIn(f"client_call={name}", text)
            self.assertIn(f"client_result={name} rc=0 status=0", text)
        self.assertIn("client_pair=PASS same_program_memory=1 fresh_backend_call=1", text)
        self.assertEqual(text.count("fd_closed=1"), 4)

    def test_fault_snapshots_are_zero_for_successes(self):
        text = read_log("same-process-client.log")
        self.assertGreaterEqual(text.count("fault_count=0"), 4)
        self.assertNotIn("completion_unproven=1", text)

    def test_kernel_log_access_limitation_is_preserved(self):
        dmesg = read_log("dmesg-after-same-process.log")
        self.assertTrue("Operation not permitted" in dmesg or "Permission denied" in dmesg)
        self.assertTrue((LOGS / "logcat-kernel-after-same-process.log").is_file())

    def test_backend_contract_has_no_environment_or_process_exit(self):
        source = (ROOT / "quasar/src/sgpu_submit.c").read_text(encoding="utf-8")
        header = (ROOT / "quasar/include/sgpu_submit.h").read_text(encoding="utf-8")
        self.assertNotIn("getenv(", source)
        self.assertNotIn("exit(", source)
        self.assertIn("struct sgpu_ioctl_result", header)
        self.assertIn("retirement_deferred", header)


if __name__ == "__main__":
    unittest.main()
