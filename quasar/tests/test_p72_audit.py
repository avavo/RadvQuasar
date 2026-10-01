"""Host parser checks; these never stand in for GPU evidence."""
import importlib.util
from pathlib import Path
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[1] / "scripts" / "analyze-p72-audit.py"
spec = importlib.util.spec_from_file_location("p72_audit", SCRIPT)
audit = importlib.util.module_from_spec(spec)
spec.loader.exec_module(audit)


class CapabilityParser(unittest.TestCase):
    def test_conservative_classification_and_negative_limits(self):
        text = """DEVICE name=fixture
API 1 3 0
INSTANCE_EXT VK_KHR_surface 25
INSTANCE_ENABLED VK_KHR_surface
EXT VK_EXT_robustness2 1
FEATURE VkPhysicalDeviceFeatures geometryShader 1
FEATURE VkPhysicalDeviceFeatures textureCompressionBC 0
LIMIT minTexelOffset -8
LIMIT maxPushConstantsSize 128
FORMAT 1 0 7 0
FORMAT 2 0 0 0
QUEUE 0 3 1
PROPERTY robustness2 storageAlignment=4 uniformAlignment=4
capability_audit=COLLECTED execution_proven=0
"""
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "caps.log"
            path.write_text(text, encoding="utf-8")
            caps = audit.snapshot(path, {"1": "FORMAT_ONE"})
        self.assertEqual(caps["limits"]["minTexelOffset"], -8)
        self.assertEqual(caps["formats"]["1"]["name"], "FORMAT_ONE")
        self.assertEqual(caps["formats"]["2"]["status"], "UNSUPPORTED")
        self.assertEqual(caps["features"]["VkPhysicalDeviceFeatures.geometryShader"]["status"], "ADVERTISED_BUT_UNVERIFIED")
        req = {"minimum_api": [1, 3], "min_push_constants": 256, "requirements": [
            {"kind": "feature", "name": "VkPhysicalDeviceFeatures.textureCompressionBC"},
            {"kind": "extension", "name": "VK_EXT_robustness2"}]}
        checked = audit.check(caps, req)
        self.assertEqual(checked["missing"], ["maxPushConstantsSize>=256", "VkPhysicalDeviceFeatures.textureCompressionBC"])
        self.assertFalse(checked["execution_proven"])

    def test_incomplete_snapshot_is_rejected(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "caps.log"
            path.write_text("API 1 3 0\n", encoding="utf-8")
            with self.assertRaises(ValueError):
                audit.snapshot(path)


if __name__ == "__main__":
    unittest.main()
