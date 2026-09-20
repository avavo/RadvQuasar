"""Audit the opt-in RADV-to-Quasar compute installation proof."""
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
REPORT = ROOT / 'data/devices/SM-S926B/2026-09-19-radv-quasar-install-01'
PATCH = ROOT / 'quasar/radv-integration/0003-quasar-compute-install.patch'


class RadvQuasarInstallEvidence(unittest.TestCase):
    def test_exact_artifact_reached_gpu(self):
        manifest = json.loads((REPORT / 'manifest.json').read_text(encoding='utf-8'))
        self.assertEqual(manifest['sourceCommit'],
                         'b14b8774b8b139a6f11f0948e499ab8cef663d14')
        self.assertEqual(manifest['buildActions'], '845/845')
        self.assertEqual(manifest['artifactSha256'],
                         '4B85E807987F965548518B30DCE7EF9D782B1DEEE445A07FF21203F12A17884E')
        self.assertEqual(manifest['programDigest'], '0x712c88d204ca0b4a')
        for field in ('programInstalled', 'queueSubmitted', 'queueCompleted',
                      'repeatPassed', 'unsupportedShaderFailedClosed',
                      'normalAcoPathPassed', 'gpuTested'):
            self.assertTrue(manifest[field], field)
        self.assertFalse(manifest['acoCompiledTargetShader'])
        self.assertEqual(manifest['lanes'], 64)
        self.assertEqual(manifest['wrong'], 0)
        self.assertEqual(manifest['guardViolations'], 0)

    def test_primary_log_closes_the_chain(self):
        log = (REPORT / 'run.log').read_text(encoding='utf-8')
        for marker in ('vkCreateComputePipelines=VK_SUCCESS',
                       'program_digest=0x712c88d204ca0b4a',
                       'program_installed=1 aco_compiled=0 compiler=quasar',
                       'vkQueueSubmit=VK_SUCCESS',
                       'vkQueueWaitIdle=VK_SUCCESS',
                       'readback lanes=64 wrong=0 guard_violations=0',
                       'vk_compute=PASS'):
            self.assertIn(marker, log)

    def test_install_path_is_opt_in_cache_isolated_and_fail_closed(self):
        patch = PATCH.read_text(encoding='utf-8')
        for marker in ('RADV_QUASAR_INSTALL', 'RADV_BINARY_TYPE_LEGACY',
                       'radv_quasar_build_binary', 'skip_shaders_cache |=',
                       'program_installed=1 aco_compiled=0',
                       'cs_stage->args.num_user_sgprs != 3',
                       'descriptor_sets[0].sgpr_idx != 2',
                       'cs_stage->info.wave_size != 64',
                       'radv_shader_create(device, cache, cs_binary'):
            self.assertIn(marker, patch)
        self.assertIn('for (uint32_t i = 0; i < 0x140 / sizeof(uint32_t); i++)',
                      patch)

        rejected = (REPORT / 'fail-closed.log').read_text(encoding='utf-8')
        self.assertIn('rc=-95 accepted=0', rejected)
        self.assertIn('program_installed=0 aco_compiled=0 fail_closed=1', rejected)
        self.assertNotIn('program_installed=1', rejected)

    def test_normal_aco_path_remains_available(self):
        log = (REPORT / 'aco-regression.log').read_text(encoding='utf-8')
        self.assertIn('RADV_QUASAR_INSTALL=unset', log)
        self.assertIn('vkCreateComputePipelines=VK_SUCCESS', log)
        self.assertIn('vk_compute=PASS', log)


if __name__ == '__main__':
    unittest.main()
