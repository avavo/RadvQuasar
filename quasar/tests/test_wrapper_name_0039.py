import json
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PATCH = ROOT / 'quasar/radv-integration/mesa-26.3-devel/wrapper-device-name-20261006/0039-xclipse940-wrapper-device-name.patch'


class WrapperName0039Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.patch = PATCH.read_text(encoding='utf-8')
        cls.added = '\n'.join(line[1:] for line in cls.patch.splitlines()
                              if line.startswith('+') and not line.startswith('+++'))

    def test_only_identity_file_changed(self):
        self.assertEqual(re.findall(r'^\+\+\+ b/(.*)$', self.patch, re.M),
                         ['src/amd/vulkan/radv_physical_device.c'])
        for token in ('emulate_bc', 'driverID', 'flush_bits', 'gfx_level'):
            self.assertNotIn(token, self.added)

    def test_940_only_and_truthful_name(self):
        self.assertIn('pdev->info.xclipse_model == AC_XCLIPSE_940', self.added)
        self.assertIn('"Quasar Xclipse 940 %s Mesa %s%s"', self.added)
        self.assertIn('else', self.added)
        self.assertIn('"Quasar %s Mesa %s%s"', self.added)
        self.assertIn('sizeof(pdev->marketing_name)', self.added)

    def test_driver_id_fix_preserved(self):
        old = (ROOT / 'quasar/radv-integration/mesa-26.3-devel/wrapper-driver-id-20261003/0024-xclipse-wrapper-samsung-driver-id.patch').read_text()
        self.assertIn('VK_DRIVER_ID_SAMSUNG_PROPRIETARY', old)
        self.assertNotIn('-   p->driverID', self.patch)

    def test_package_replay_and_label(self):
        script = (ROOT / 'quasar/scripts/verify-mesa-series.py').read_text()
        self.assertIn('0039-xclipse940-wrapper-device-name.patch', script)
        self.assertIn('default=22', script)
        meta = json.loads((ROOT / 'packages/quasar940-adrenotools/perf6-r2/meta.json').read_text())
        self.assertEqual(meta['packageVersion'], 'Quasar-v0.2.5-perf6-r2')
        self.assertIn('experimental', meta['name'])

    def test_probe_uses_installed_predicate_without_vulkan(self):
        probe = (ROOT / 'quasar/tools/bcn-layer-name-probe.c').read_text()
        self.assertIn('dlsym(lib, "_Z10is_xclipsePKc")', probe)
        self.assertIn('gpu_tested=0', probe)
        self.assertNotIn('vkCreateDevice', probe)


if __name__ == '__main__':
    unittest.main()
