import json
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PACKAGES = ROOT / 'packages/quasar940-adrenotools'


class Geom8Perf1Tests(unittest.TestCase):
    def test_metadata(self):
        for label in ('geom8', 'perf1'):
            meta = json.loads((PACKAGES / label / 'meta.json').read_text())
            self.assertEqual(meta['libraryName'], 'vulkan.quasar.so')
            self.assertEqual(meta['minApi'], 34)
            self.assertIn('game', meta['description'].lower())

    def test_perf_addon_changes_only_default(self):
        patch = (ROOT / 'quasar/radv-integration/mesa-26.3-devel/bcn-decode-20261005/perf1-default-mode2.patch').read_text()
        added = [line for line in patch.splitlines() if line.startswith('+') and not line.startswith('+++')]
        removed = [line for line in patch.splitlines() if line.startswith('-') and not line.startswith('---')]
        self.assertEqual(added, ['+         v = RADV_XCLIPSE_HANG_WA_TS;'])
        self.assertEqual(removed, ['-         v = RADV_XCLIPSE_HANG_WA_DRAW;'])

    def test_game_limit_and_safe_default_documented(self):
        self.assertIn('NOT PROVEN', (PACKAGES / 'perf1/README.md').read_text())
        self.assertIn('permanece default', (PACKAGES / 'geom8/README.md').read_text())


if __name__ == '__main__':
    unittest.main()
