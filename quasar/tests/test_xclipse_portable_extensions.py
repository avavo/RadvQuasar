"""Check extension advertisement and feature gates for the shared Xclipse paths."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]
SOURCE = (ROOT / "mesa/src/amd/vulkan/radv_physical_device.c").read_text(encoding="utf-8")


class XclipsePortableExtensions(unittest.TestCase):
    def test_extension_group_has_matching_advertisements(self):
        group = SOURCE.split("radv_xclipse_portable_extensions[] = {", 1)[1].split("};", 1)[0]
        names = re.findall(r'"VK_([A-Za-z0-9_]+)"', group)
        self.assertEqual(len(names), len(set(names)))
        self.assertGreaterEqual(len(names), 20)
        for name in names:
            with self.subTest(extension=name):
                match = re.search(r"\." + re.escape(name) + r"\s*=\s*([^,]+),", SOURCE)
                self.assertIsNotNone(match)
                self.assertIn("quasar_soc_is_supported_xclipse", match.group(1))

    def test_feature_and_property_gates(self):
        features = (
            "imageTilingControl", "subpassMergeFeedback", "vertexAttributeRobustness",
            "shaderSubgroupPartitioned", "dedicatedAllocationImageAliasing",
            "linearColorAttachment", "pipelineCacheIncrementalMode", "throttleHint",
            "pipelinePropertiesIdentifier", "bufferDeviceAddressAllocationAlignment",
            "descriptorSetHostMapping", "descriptorPoolOverallocation", "indirectCopy",
        )
        for name in features:
            with self.subTest(feature=name):
                match = re.search(r"\." + re.escape(name) + r"\s*=\s*([^,]+),", SOURCE)
                self.assertIsNotNone(match)
                self.assertIn("quasar_soc_is_supported_xclipse", match.group(1))
        self.assertIn("VK_SUBGROUP_FEATURE_PARTITIONED_BIT_NV", SOURCE)


if __name__ == "__main__":
    unittest.main()
