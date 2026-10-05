"""Metadata/packager safety tests; these are not BCn GPU tests."""
import json
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
PACKAGE = ROOT / "packages/quasar940-adrenotools/geom3"
SCRIPT = ROOT / "quasar/scripts/build-geom3-package.ps1"
POWERSHELL = shutil.which("pwsh") or shutil.which("powershell")


class Geom3MetadataTests(unittest.TestCase):
    def test_adrenotools_root_metadata(self):
        metadata = json.loads((PACKAGE / "meta.json").read_text(encoding="utf-8-sig"))
        self.assertEqual(metadata["schemaVersion"], 1)
        self.assertEqual(metadata["packageVersion"], "Quasar-v0.2.5-geom3")
        self.assertEqual(metadata["libraryName"], "vulkan.quasar.so")
        self.assertEqual(metadata["minApi"], 34)
        self.assertIn("experimental", metadata["description"])

    def test_activation_is_private_not_original_library(self):
        activation = (PACKAGE / "activation-ludashi.txt").read_text(encoding="utf-8")
        self.assertIn("VK_LAYER_PATH=/data/user/0/com.ludashi.benchmark/files/quasar-geom3-bcn/layer", activation)
        self.assertIn("VK_INSTANCE_LAYERS=VK_LAYER_BCN_BCnLayer", activation)
        self.assertIn("Remove DISABLE_BCN_COMPUTE", activation)
        self.assertIn("NOT automatically activated", activation)

    def test_shader_license_retains_permission_and_copyright(self):
        license_text = (PACKAGE / "LICENSE-decoder-shaders.txt").read_text(encoding="utf-8")
        self.assertIn("Hans-Kristian Arntzen", license_text)
        self.assertIn("Permission is hereby granted", license_text)
        self.assertIn("THE SOFTWARE IS PROVIDED", license_text)


@unittest.skipUnless(POWERSHELL, "PowerShell unavailable")
class Geom3PackagerSafetyTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.directory = Path(self.temporary.name)
        self.layer = self.directory / "layer"
        self.source = self.directory / "source"
        self.layer.mkdir()
        self.source.mkdir()
        self.driver = self.directory / "driver.so"
        self.driver.write_bytes(b"not ELF")
        (self.layer / "libbcn_layer.so").write_bytes(b"not ELF")
        (self.layer / "libbcn_layer.json").write_text("{}", encoding="utf-8")
        (self.source / "LICENSE").write_text("test license", encoding="utf-8")
        self.output = self.directory / "output"

    def invoke(self):
        return subprocess.run(
            [POWERSHELL, "-NoProfile", "-NonInteractive", "-File", str(SCRIPT),
             "-DriverSo", str(self.driver), "-LayerBuild", str(self.layer),
             "-LayerSource", str(self.source), "-Output", str(self.output)],
            capture_output=True, text=True, errors="replace", timeout=30)

    def test_existing_output_is_preserved(self):
        self.output.mkdir()
        sentinel = self.output / "sentinel"
        sentinel.write_bytes(b"preserve me")
        result = self.invoke()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Refusing existing output", result.stdout + result.stderr)
        self.assertEqual(sentinel.read_bytes(), b"preserve me")
        self.assertEqual(sorted(path.name for path in self.output.iterdir()), ["sentinel"])

    def test_non_elf_input_is_rejected_without_output(self):
        result = self.invoke()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Not an ELF64", result.stdout + result.stderr)
        self.assertFalse(self.output.exists())

    def test_unreviewed_elf_is_not_silently_renamed_geom3(self):
        header = bytearray(20)
        header[:6] = b"\x7fELF\x02\x01"
        header[16] = 3
        header[18] = 0xB7
        self.driver.write_bytes(header)
        (self.layer / "libbcn_layer.so").write_bytes(header)
        result = self.invoke()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("not the reviewed geom2", result.stdout + result.stderr)
        self.assertFalse(self.output.exists())


if __name__ == "__main__":
    unittest.main()
