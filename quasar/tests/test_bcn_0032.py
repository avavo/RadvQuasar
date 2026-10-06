import json
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PATCH = ROOT / 'quasar/radv-integration/mesa-26.3-devel/bcn-astc-20261005/0032-xclipse940-bcn-astc.patch'


class Bcn0032Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.patch = PATCH.read_text(encoding='utf-8')
        cls.added = '\n'.join(l[1:] for l in cls.patch.splitlines() if l.startswith('+') and not l.startswith('+++'))

    def test_scope_does_not_change_submission_or_compiler(self):
        files = re.findall(r'^\+\+\+ b/(.*)$', self.patch, re.M)
        self.assertEqual(len(files), 12)
        for path in files:
            self.assertNotIn('winsys', path)
            self.assertNotIn('radv_cmd_buffer', path)
            self.assertNotIn('/aco_', path)

    def test_native_descriptors_require_explicit_940_opt_in(self):
        for token in ('pdev->info.xclipse_model == AC_XCLIPSE_940', 'getenv("RADV_XCLIPSE_BC_TRANSCODE_ASTC")',
                      'getenv("RADV_XCLIPSE_NATIVE_ASTC")', 'astc && !strcmp(astc, "1")', 'if (info->xclipse_astc_4x4)'):
            self.assertIn(token, self.added)
        self.assertNotIn('BCN_TRANSCODE_TO_ASTC', self.added)

    def test_carrier_is_consistent_in_alloc_decode_and_view(self):
        for token in ('radv_bc_target_format(', 'image->planes[1].format', 'bc_variant(format, carrier)',
                      'bc_store_format(carrier)', 'components.r = radv_bc_astc_component',
                      'VK_ERROR_FORMAT_NOT_SUPPORTED'):
            self.assertIn(token, self.added)
        self.assertIn('return VK_FORMAT_R32G32B32A32_UINT;', self.patch)

    def test_edge_clamp_and_independent_channels(self):
        for token in ('min(t & 3, valid_x - 1)', 'min(t >> 2, valid_y - 1)',
                      'astc_encode_ldr(pixels, channels)', 'weights[2u*i+1u] = green',
                      'weights[2u*i+1u] = range == 0u', 'if (alpha) astc_write(block, 62u, 3u, 2u)'):
            self.assertIn(token, self.added)

    def test_cpu_oracle_is_not_the_encoder_itself(self):
        script = (ROOT / 'quasar/scripts/test-astc-pack.py').read_text()
        self.assertIn("str(args.astcenc), '-dl'", script)
        self.assertIn("'quality_accepted': False", script)
        self.assertIn('constant_errors', script)

    def test_package_and_native_probe_remain_experimental(self):
        meta = json.loads((ROOT / 'packages/quasar940-adrenotools/astc1/meta.json').read_text())
        self.assertEqual(meta['libraryName'], 'vulkan.quasar.so')
        self.assertIn('opt-in', meta['description'])
        runner = (ROOT / 'quasar/scripts/run-astc-device.sh').read_text()
        for token in ('ps -A', 'gpu_info', 'timeout -s KILL 25', 'cmp -s',
                      'RADV_XCLIPSE_BC_TRANSCODE_ASTC=0', 'no_submit'):
            if token == 'no_submit':
                self.assertIn(token, (ROOT / 'quasar/tools/vk-astc-probe.c').read_text())
            else:
                self.assertIn(token, runner)


if __name__ == '__main__':
    unittest.main()
