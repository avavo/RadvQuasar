import importlib.util
from pathlib import Path
import unittest

SCRIPT = Path(__file__).resolve().parents[1] / "scripts/compare-device-extensions.py"
SPEC = importlib.util.spec_from_file_location("compare_device_extensions", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class ExtensionComparisonTests(unittest.TestCase):
    def test_probe_and_audit(self):
        old = MODULE.select("extension=VK_EXT_a:1\nextension=VK_EXT_b:2")
        new = MODULE.select("EXT VK_EXT_b 3\nEXT VK_KHR_c 1")
        self.assertEqual(MODULE.compare(old, new), {
            "old_count": 2, "new_count": 2,
            "removed": {"VK_EXT_a": 1}, "added": {"VK_KHR_c": 1},
            "version_changes": {"VK_EXT_b": {"old": 2, "new": 3}},
        })

    def test_multiple_winlator_runs(self):
        line = "12-22 10:00:00.000 12 34 D Winlator_Renderer: Available Vulkan device extension: "
        text = line + "VK_EXT_a (specVersion=1)\n" + line + "VK_EXT_a (specVersion=2)"
        with self.assertRaises(ValueError):
            MODULE.select(text)
        self.assertEqual(MODULE.select(text, 2), {"VK_EXT_a": 2})

    def test_repeated_identical_runs(self):
        self.assertEqual(MODULE.select("extension=VK_EXT_a:1\nextension=VK_EXT_a:1"), {"VK_EXT_a": 1})

    def test_empty_is_rejected(self):
        with self.assertRaises(ValueError):
            MODULE.select("173 extensions")


if __name__ == "__main__":
    unittest.main()
