import json
import subprocess
import sys
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
VERIFY = ROOT / "quasar/scripts/verify-diag-addon.py"
PACKAGE = ROOT / "packages/quasar940-adrenotools/rdr2-diag1"


class Rdr2DiagPackageTests(unittest.TestCase):
    def test_metadata_labels_diagnostic_not_fix(self):
        metadata = json.loads((PACKAGE / "meta.json").read_text(encoding="utf-8-sig"))
        self.assertEqual(metadata["libraryName"], "vulkan.quasar.so")
        self.assertEqual(metadata["packageVersion"], "Quasar-v0.2.5-rdr2-diag1")
        self.assertIn("diagnostic, not a fix", metadata["description"])
        self.assertIn("no diag6 serialization", metadata["description"])

    def reject(self, addon, count, message):
        result = subprocess.run(
            [sys.executable, str(VERIFY), "unused", "unused.json", "--addon", addon,
             "--production-count", str(count)], capture_output=True, text=True,
            errors="replace", timeout=20)
        self.assertEqual(result.returncode, 2)
        self.assertIn(message, result.stderr)

    def test_rdr2_cannot_use_default_0019(self):
        self.reject("rdr2-diag1", 19, "pinned to production 0001-0025")

    def test_diag2_cannot_use_default_0019(self):
        self.reject("rdr2-diag2", 19, "pinned to production 0001-0025")

    def test_diag3_cannot_use_default_0019(self):
        self.reject("rdr2-diag3", 19, "pinned to production 0001-0025")

    def test_diag3_capture_is_bounded_and_not_gpu_serialization(self):
        metadata = json.loads((PACKAGE.with_name("rdr2-diag3") / "meta.json").read_text())
        self.assertIn("diagnostic, not a fix", metadata["description"])
        patch = (ROOT / "quasar/radv-integration/mesa-26.3-devel/rdr2-diag1-20261005/first-timeout-capture.patch").read_text()
        self.assertIn("FIRST_TIMEOUT", patch)
        self.assertIn("DIAG_IB_BUDGET (16u << 20)", patch)
        self.assertIn("DIAG_IB_LIMIT (64u << 10)", patch)
        self.assertIn("O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600", patch)
        self.assertNotIn("radv_queue.c", patch)
        self.assertNotIn("RADV_DEBUG_HANG", patch)

    def test_diag2_is_a_candidate_with_narrow_patch(self):
        metadata = json.loads((PACKAGE.with_name("rdr2-diag2") / "meta.json").read_text(encoding="utf-8-sig"))
        self.assertIn("not a proven RDR2 fix", metadata["description"])
        patch = (ROOT / "quasar/radv-integration/mesa-26.3-devel/rdr2-diag1-20261005/winsys-available-ab.patch").read_text()
        self.assertIn("WAIT_FLAGS_WAIT_AVAILABLE", patch)
        self.assertIn("EOPNOTSUPP", patch)
        self.assertNotIn("a/src/vulkan/runtime", patch)
        self.assertNotIn("radv_queue.c", patch)

    def test_visual_does_not_silently_accept_0025(self):
        self.reject("visual4", 25, "production 25 is supported only")

    def test_legacy_diag1_is_not_rebased(self):
        self.reject("diag1", 25, "production 25 is supported only")


if __name__ == "__main__":
    unittest.main()
