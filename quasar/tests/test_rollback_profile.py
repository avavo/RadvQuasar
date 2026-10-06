import json
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MESA = ROOT / 'quasar/radv-integration/mesa-26.3-devel'
EVIDENCE = ROOT / 'data/devices/SM-S926B/2026-10-06-cuphead-upload-36'


class RollbackProfileTests(unittest.TestCase):
    def test_active_profile_restores_performance_but_not_bcn_astc(self):
        profile = json.loads((MESA / 'active-profile.json').read_text(encoding='utf-8'))
        self.assertEqual(profile['name'], 'perf-restored')
        self.assertEqual(profile['through'], 39)
        self.assertEqual(profile['patch_numbers'], list(range(1, 30)) + list(range(33, 40)))
        self.assertEqual(profile['disabled_patches'], [30, 31, 32])
        self.assertEqual(profile['diagnostic_addons'], [])
        self.assertFalse(profile['game_verified'])
        self.assertIn('PASS', profile['game_result'])
        self.assertTrue((ROOT / profile['game_result_evidence']).is_file())

    def test_replay_is_exact_old_series_and_keeps_driver_id(self):
        record = json.loads((EVIDENCE / 'replay-rollback29.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(record['status'], 'PASS')
        self.assertEqual(record['base'], 'e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35')
        self.assertEqual(len(record['series']), 29)
        for number, patch in enumerate(record['series'], 1):
            self.assertEqual(Path(patch).name[:4], f'{number:04d}')
            self.assertNotRegex(patch, r'003[0-9]-|cuphead-upload|memsync-diag')
        self.assertIn('0024-xclipse-wrapper-samsung-driver-id.patch', record['series'][23])
        self.assertEqual(record['series'][-1], 'prefetch-20261005/0029-xclipse940-no-cp-dma-prefetch.patch')
        self.assertFalse(record.get('diagnostic_addon'))

    def test_package_defaults_and_replay_guards(self):
        builder = (ROOT / 'quasar/scripts/build-astc-package.ps1').read_text(encoding='utf-8')
        self.assertIn("[string]$Variant='perf-restored'", builder)
        self.assertIn("'rollback29' {29}", builder)
        self.assertIn("$profile.name -ne 'perf-restored'", builder)
        self.assertIn("$expectedNumbers=@(1..29) + @(33..39)", builder)
        self.assertIn("$record.profile -ne 'perf-restored'", builder)
        self.assertIn("$record.diagnostic_addon", builder)
        self.assertIn("/003[0-9]-|cuphead-upload|memsync-diag", builder)
        self.assertIn("$record.series[28] -ne 'prefetch-20261005/0029-xclipse940-no-cp-dma-prefetch.patch'", builder)
        self.assertIn("Refusing to overwrite an output", builder)

    def test_build_manifest_does_not_claim_game_success(self):
        manifest = json.loads((EVIDENCE / 'manifest-rollback29.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(manifest['package'], 'rollback29')
        self.assertEqual(manifest['patches'], 29)
        self.assertFalse(manifest['gpu_tested'])
        self.assertFalse(manifest['native_astc_default'])
        self.assertEqual(manifest['hang_wait_default'], 1)
        self.assertEqual(len(manifest['artifacts']), 2)
        for artifact in manifest['artifacts']:
            self.assertGreater(artifact['bytes'], 0)
            self.assertTrue(re.fullmatch(r'[0-9a-f]{64}', artifact['sha256']))
        guide = (ROOT / 'packages/quasar940-adrenotools/rollback29/README.md').read_text(encoding='utf-8')
        self.assertIn('TESTED / FAIL visual', guide)
        self.assertIn('0024 (driverID', guide)
        self.assertIn('0039 (nome', guide)

    def test_restored_replay_omits_bcn_astc_and_diagnostics(self):
        record = json.loads((EVIDENCE / 'replay-perf-restored.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(record['status'], 'PASS')
        self.assertEqual(record['profile'], 'perf-restored')
        self.assertEqual(record['disabled_patches'], [30, 31, 32])
        numbers = [int(Path(path).name[:4]) for path in record['series']]
        self.assertEqual(numbers, list(range(1, 30)) + list(range(33, 40)))
        self.assertFalse(record.get('diagnostic_addon'))
        self.assertNotIn('src/amd/vulkan/radv_cuphead_draw.c', record['files_lf_sha256'])

    def test_restored_manifest_is_not_retrospectively_game_tested(self):
        manifest = json.loads((EVIDENCE / 'manifest-perf-restored.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(manifest['patches'], 36)
        self.assertEqual(manifest['package'], 'perf-restored')
        self.assertFalse(manifest['gpu_tested'])
        meta = json.loads((ROOT / 'packages/quasar940-adrenotools/perf-restored/meta.json').read_text())
        self.assertIn('No recent BCn/ASTC 0030-0032', meta['description'])


if __name__ == '__main__':
    unittest.main()
