"""Audit the build-only RADV-to-Quasar shadow seam."""
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
REPORT = ROOT / 'data/devices/SM-S926B/2026-09-19-radv-shadow-build-01'


class RadvShadowBuildEvidence(unittest.TestCase):
    def test_manifest_is_explicitly_build_only(self):
        manifest = json.loads((REPORT / 'manifest.json').read_text(encoding='utf-8'))
        self.assertEqual(manifest['sourceCommit'],
                         'b14b8774b8b139a6f11f0948e499ab8cef663d14')
        self.assertEqual(manifest['actions'], '843/843')
        self.assertEqual(manifest['artifactSha256'],
                         '9F1A00DDCA68979977038DF4CB0E34E8A9E5FA9C7D42A2D5E1268D001D8F1204')
        self.assertTrue(manifest['quasarShadowCompiled'])
        for field in ('runtimeSwitchDefault', 'programInstalled', 'gpuTested',
                      'safeForXclipse940'):
            self.assertFalse(manifest[field], field)

    def test_overlay_is_fail_closed_and_non_installing(self):
        patch = (ROOT / 'quasar/radv-integration/0001-quasar-nir-shadow.patch').read_text()
        for marker in ("'quasar-source-dir'", 'nir_shader_clone(NULL, nir)',
                       'sgpu_nir_compile_program(copy',
                       'program_installed=0 gpu_opened=0',
                       'radv_shader_nir_to_asm'):
            if marker == 'radv_shader_nir_to_asm':
                # The overlay deliberately does not replace this existing call.
                self.assertNotIn('-   struct radv_shader_binary *cs_binary', patch)
            else:
                self.assertIn(marker, patch)

    def test_bridge_preserves_destination_until_success(self):
        source = (ROOT / 'quasar/src/sgpu_nir_bridge.c').read_text()
        self.assertIn('uint32_t *program = malloc(SGPU_ADD_PROGRAM_BYTES)', source)
        self.assertIn('if (!rc) {', source)
        self.assertIn('memcpy(destination, program, SGPU_ADD_PROGRAM_BYTES)', source)
        self.assertLess(source.index('if (!rc) {'), source.index('memcpy(destination'))


if __name__ == '__main__':
    unittest.main()
