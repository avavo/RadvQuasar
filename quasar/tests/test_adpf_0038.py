import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PATCH = ROOT / 'quasar/radv-integration/mesa-26.3-devel/adpf-lifecycle-20261006/0038-xclipse-adpf-lifecycle.patch'


class Adpf0038Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.patch = PATCH.read_text(encoding='utf-8')
        cls.added = '\n'.join(line[1:] for line in cls.patch.splitlines()
                              if line.startswith('+') and not line.startswith('+++'))

    def test_threads_are_joined_before_library_unload(self):
        for token in ('pthread_cond_broadcast', 'pthread_join(worker, NULL)',
                      'adpf.close_session(adpf_session)', 'dlclose(adpf_library)'):
            self.assertIn(token, self.added)
        self.assertLess(self.added.index('pthread_join(worker, NULL)'),
                        self.added.index('dlclose(adpf_library)'))
        self.assertIn('-   pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);', self.patch)

    def test_hint_api_and_init_are_serialized(self):
        self.assertIn('pthread_mutex_lock(&adpf_mtx)', self.added)
        self.assertIn('adpf_last_frame_ns = os_time_get_nano();', self.added)
        self.assertIn('while (adpf_stopping)', self.added)
        self.assertIn('adpf_devices++ == 0', self.added)
        self.assertIn('!adpf_devices || adpf_stopping || state == ADPF_OFF', self.added)

    def test_device_scope_is_940_only_and_default_false(self):
        self.assertIn('pdev->info.xclipse_model == AC_XCLIPSE_940', self.added)
        self.assertIn('queue->base.device->xclipse_adpf && fence != NULL', self.added)
        self.assertIn('queue->vk.base.device->xclipse_adpf', self.added)
        self.assertIn('vk_xclipse_adpf_release();', self.added)

    def test_patch_does_not_touch_gpu_or_shader_paths(self):
        files = re.findall(r'^\+\+\+ b/(.*)$', self.patch, re.M)
        self.assertEqual(len(files), 6)
        for path in files:
            self.assertNotIn('winsys', path)
            self.assertNotIn('radv_shader', path)
            self.assertNotIn('radv_cmd_buffer', path)
            self.assertNotIn('radv_cs', path)
            self.assertNotIn('radv_formats', path)

    def test_runtime_failure_disables_hints(self):
        self.assertIn('result == EPIPE', self.added)
        self.assertIn('adpf_worker_stop = true;', self.added)
        self.assertIn('!adpf.close_session', self.added)

    def test_replay_supports_current_series(self):
        script = (ROOT / 'quasar/scripts/verify-mesa-series.py').read_text()
        self.assertIn('range(22, 40)', script)
        self.assertIn('0038-xclipse-adpf-lifecycle.patch', script)
        self.assertLess(script.index('paths.add(path)'), script.index('archive ='))


if __name__ == '__main__':
    unittest.main()
