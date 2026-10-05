import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PATCH = ROOT / 'quasar/radv-integration/mesa-26.3-devel/bcn-decode-20261005/0031-bcn-decoder-specialization.patch'


class Bcn0031Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.patch = PATCH.read_text(encoding='utf-8-sig')
        cls.added = '\n'.join(line[1:] for line in cls.patch.splitlines()
                              if line.startswith('+') and not line.startswith('+++'))

    def test_only_decoder_changes(self):
        self.assertEqual(set(re.findall(r'^\+\+\+ b/(.*)$', self.patch, re.M)), {
            'src/amd/vulkan/meta/radv_meta_bc_decode.c', 'src/compiler/glsl/bc_decoder.glsl'})
        for token in ('radv_cmd_buffer', 'RADV_DEBUG_HANG', 'HANG_WA', 'VK_FORMAT_BC3_UNORM_BLOCK'):
            self.assertNotIn(token, self.added)

    def test_cache_key_covers_both_specializations(self):
        for token in ('uint32_t format;', 'uint32_t statistics;', 'key.format =',
                      'key.statistics = ac_xclipse_log_level() >= 1;',
                      'const uint32_t constants[2] = {key.format, key.statistics}',
                      '.pSpecializationInfo = &specialization'):
            self.assertIn(token, self.added)

    def test_generic_control_and_statistics_preserved(self):
        self.assertIn('getenv("RADV_XCLIPSE_BC_SPECIALIZE")', self.added)
        self.assertIn('UINT32_MAX', self.added)
        self.assertIn('bc_specialized_format < 0 ? pc.format : bc_specialized_format', self.added)
        self.assertIn('bc_statistics && pc.hash_slot >= 0', self.added)
        self.assertIn('bc_statistics && ((bx | by) & 7) == 0', self.added)

    def test_lut_is_optional_but_unused_descriptor_is_valid(self):
        self.assertIn('variant == BC_VARIANT_EAC && !bc_eac_lut_init(device)', self.added)
        self.assertIn('if (device->meta_state.xclipse_bc.eac_lut_bo)', self.added)
        self.assertIn('device->meta_state.xclipse_bc.hist_va', self.added)
        self.assertIn('BC_EAC_LUT_BYTES : BC_HIST_BYTES', self.added)

    def test_benchmark_checks_pixels_and_guards(self):
        probe = (ROOT / 'quasar/tools/vk-bcn-bench.inc').read_text()
        self.assertIn('VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT', probe)
        self.assertIn('timestampValidBits', probe)
        self.assertIn('if (bits < 64)', probe)
        self.assertIn('total_wrong += wrong; total_guards += guards;', probe)
        self.assertIn('game_tested=0', probe)


if __name__ == '__main__':
    unittest.main()
