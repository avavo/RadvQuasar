import importlib.util
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PATCH = ROOT / "quasar/radv-integration/mesa-26.3-devel/bcn-decode-20261005/0030-xclipse940-bcn-decode.patch"


class Bcn0030Tests(unittest.TestCase):
    def setUp(self):
        self.patch = PATCH.read_text(encoding="utf-8")
        self.added = "\n".join(line[1:] for line in self.patch.splitlines()
                               if line.startswith("+") and not line.startswith("+++"))

    def test_narrow_driver_delta(self):
        paths = re.findall(r"^\+\+\+ b/(.*)$", self.patch, re.M)
        self.assertEqual(set(paths), {
            "src/amd/vulkan/meta/radv_meta_copy.c", "src/amd/vulkan/radv_formats.c",
            "src/amd/vulkan/radv_physical_device.c", "src/compiler/glsl/bc_decoder.glsl"})
        self.assertNotIn("RADV_DEBUG_HANG", self.added)

    def test_buffer_upload_calls_bc_decoder_and_flush(self):
        self.assertIn("radv_meta_decode_bc(cmd_buffer, dst_image, pCopyBufferToImageInfo->dstImageLayout", self.added)
        self.assertIn("radv_meta_decode_bc_flush(cmd_buffer, dst_image, pCopyBufferToImageInfo->regionCount)", self.added)

    def test_image_copy_uses_destination_texel_extent(self):
        self.assertIn("pCopyImageInfo->pRegions[r].dstOffset, dst_extent", self.added)

    def test_lossy_carriers_are_not_default_mappings(self):
        for fmt in ("R8_UNORM", "R8G8_UNORM", "R8G8B8A8_UNORM"):
            self.assertIn("return VK_FORMAT_" + fmt, self.added)
        self.assertNotIn("return VK_FORMAT_BC3_UNORM_BLOCK", self.added)
        self.assertNotIn("return VK_FORMAT_EAC_R11G11_UNORM_BLOCK", self.added)
        self.assertIn("defined(BC_OUT_SNORM8) || defined(BC_OUT_UNORM8)", self.added)

    def test_default_enable_is_940_only(self):
        self.assertIn("int bc = pdev->info.xclipse_model == AC_XCLIPSE_940", self.added)
        self.assertNotIn("textureCompressionBC = true", self.added)

    def test_replay_and_old_diagnostics_keep_their_boundaries(self):
        path = ROOT / "quasar/scripts/verify-mesa-series.py"
        spec = importlib.util.spec_from_file_location("bcn_series", path)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        self.assertEqual(len(module.SERIES), 22)
        self.assertEqual(len(module.PROPOSED[:9]), 9)
        self.assertEqual(module.PROPOSED[7], str(PATCH.relative_to(ROOT / "quasar/radv-integration/mesa-26.3-devel")).replace("\\", "/"))
        self.assertIn("series.PROPOSED[:args.production_count - 22]",
                      (ROOT / "quasar/scripts/verify-diag-addon.py").read_text())

    def test_runner_does_not_report_success_on_bad_pixels(self):
        runner = (ROOT / "quasar/scripts/run-bcn-emulated-device.sh").read_text()
        self.assertIn('[ "$failed" = 0 ]', runner)
        self.assertIn('failed=$((failed + 1))', runner)
        self.assertIn('[ ! -e "$OUT" ]', runner)
        self.assertIn('gpu_info', runner)
        self.assertIn('Cuphead|gta_sa|GTAIV|GTA5|RDR2|wineserver', runner)

    def test_native_reference_is_exact_and_rejects_bad_size(self):
        probe = (ROOT / "quasar/tools/vk-bcn-pattern-probe.c").read_text()
        self.assertIn('getenv("BCN_REFERENCE_DIR")', probe)
        self.assertIn('native_tolerance = 0;', probe)
        self.assertIn('count != pixel_bytes || extra != EOF || error || closed', probe)


if __name__ == "__main__":
    unittest.main()
