import hashlib
import json
import pathlib
import struct
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[2]
CAP = ROOT / "data/devices/SM-S926B/2026-09-07-literal12345678-01"
EMIT = ROOT / "data/devices/SM-S926B/2026-09-07-literal12345678-02"
SPV = ROOT / "data/devices/SM-S926B/2026-09-07-literal12345678-03"
GEN = ROOT / "data/devices/SM-S926B/2026-09-07-literal12345678-05/constructed"
TEMPLATE = ROOT / "data/devices/SM-S926B/2026-09-07-literal12345678-06"


def text(path):
    return path.read_text(encoding="utf-8")


class Literal12345678Evidence(unittest.TestCase):
    def test_capture_manifest_and_program_delta(self):
        meta = json.loads(text(CAP / "EXPERIMENT.json"))
        self.assertEqual(meta["constant"], "0x12345678")
        self.assertTrue((CAP / "DEVICE-IDENTITY.json").is_file())
        old = (ROOT / "data/devices/SM-S926B/2026-09-07-add66-01/constructed/add66.bin").read_bytes()
        new = (CAP / "capture/capture/cs-001-map-009-h10-va100040000.bin").read_bytes()
        self.assertEqual(len(old), len(new))
        self.assertEqual(hashlib.sha256(new).hexdigest().upper(),
                         "56BBA12D9356FE9CE074A180C4AC40E922FD1C563FDBB4515EF92CADA30DBD42")
        diffs = [(i, x, y) for i, (x, y) in enumerate(zip(old, new)) if x != y]
        self.assertEqual(diffs, [(0x10, 0x42, 0x78), (0x11, 0x00, 0x56),
                                 (0x12, 0x00, 0x34), (0x13, 0x00, 0x12)])
        self.assertEqual(struct.unpack_from("<I", new, 0x10)[0], 0x12345678)

    def test_vendor_capture_completed(self):
        log = text(CAP / "vendor.log")
        self.assertIn("expected_addend=305419896", log)
        self.assertIn("capture_cs=1", log)
        self.assertIn("capture_seqno=1", log)
        self.assertIn("vkWaitForFences(device,1,&fence,VK_TRUE,2000000000) result=0", log)
        self.assertIn("readback=258bf257 expected=258bf257 mismatches=0 vendor_shader=PASS", log)

    def test_emitted_literal_and_wrap_are_verified(self):
        submit = text(EMIT / "logs/submit.log")
        wrap = text(EMIT / "logs/wrap.log")
        for log in (submit, wrap):
            self.assertIn("program_source=emitted constant=305419896", log)
            self.assertIn("CS_SUBMIT", log)
            self.assertIn("WAIT_CS", log)
            self.assertIn("fence_completed=1 memory_effect_verified=1", log)
            self.assertIn("changed_words=1 bad_guards=0", log)
        self.assertIn("readback=0x258bf257 expected=0x258bf257", submit)
        self.assertIn("readback=0x00000000 expected=0x00000000", wrap)

    def test_emitted_negative_control(self):
        log = text(EMIT / "logs/no-dispatch.log")
        self.assertIn("program_source=emitted constant=305419896", log)
        self.assertIn("no_dispatch_control=PASS", log)
        self.assertIn("fence_completed=1 memory_effect_verified=0", log)
        self.assertIn("changed_words=0 bad_guards=0", log)

    def test_spirv_frontend_and_api(self):
        log = text(SPV / "logs/submit-spirv-retry.log")
        self.assertIn("spirv_parse_rc=0 gpu_opened=0", log)
        self.assertIn("shader_ir=push_u32_add_store", log)
        self.assertIn("constant=305419896 index=16 local=1,1,1", log)
        self.assertIn("program_source=spirv constant=305419896", log)
        self.assertIn("readback=0x1336597c expected=0x1336597c", log)
        self.assertIn("fence_completed=1 memory_effect_verified=1", log)

    def test_spirv_wrap_and_control(self):
        wrap = text(SPV / "logs/wrap-spirv-retry.log")
        control = text(SPV / "logs/no-dispatch-spirv-retry.log")
        self.assertIn("readback=0x00000000 expected=0x00000000", wrap)
        self.assertIn("changed_words=1 bad_guards=0", wrap)
        self.assertIn("no_dispatch_control=PASS", control)
        self.assertIn("changed_words=0 bad_guards=0", control)

    def test_offline_template_matches_capture_and_executes(self):
        manifest = json.loads(text(GEN / "manifest.json"))
        record = next(item for item in manifest["outputs"] if item["constant"] == 305419896)
        generated = GEN / record["file"]
        captured = CAP / "capture/capture/cs-001-map-009-h10-va100040000.bin"
        self.assertEqual(generated.read_bytes(), captured.read_bytes())
        self.assertEqual(hashlib.sha256(generated.read_bytes()).hexdigest(), record["sha256"])
        log = text(TEMPLATE / "logs/submit-generated.log")
        self.assertIn("reference=SGPU_SHADER_BO", log)
        self.assertIn("readback=0x1336597c expected=0x1336597c", log)
        self.assertIn("fence_completed=1 memory_effect_verified=1", log)

    def test_setup_failure_is_preserved_without_gpu_access(self):
        log = text(SPV / "logs/submit-spirv.log")
        self.assertIn("spirv_open=0 errno=2", log)
        self.assertNotIn("op=INFO", log)
        self.assertTrue((SPV / "logs/submit-spirv-retry.log").is_file())


if __name__ == "__main__":
    unittest.main()
