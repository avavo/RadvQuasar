import json
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ADDON = ROOT / 'quasar/radv-integration/mesa-26.3-devel/cuphead-upload-20261006/upload-capture.patch'


class CupheadUploadTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        patch = ADDON.read_text(encoding='utf-8')
        cls.added = '\n'.join(line[1:] for line in patch.splitlines()
                              if line.startswith('+') and not line.startswith('+++'))

    def test_scope_and_existing_map_only(self):
        for token in ('AC_XCLIPSE_940', 'VK_FORMAT_BC3_UNORM_BLOCK',
                      'region->imageExtent.width != 1024', 'region->imageExtent.height != 512',
                      'region->imageSubresource.mipLevel', 'buffer->bo->is_virtual', '!bo->cpu_map'):
            self.assertIn(token, self.added)
        for token in ('buffer_map(', 'buffer_unmap(', 'radeon_emit(', 'vkQueueSubmit'):
            self.assertNotIn(token, self.added)

    def test_bounds_and_private_finite_capture(self):
        for token in ('span > buffer->vk.size - offset',
                      'span > buffer->bo->size - bind - offset', 'stride > 65536',
                      'id > 4', 'strncmp(tmp, "/data/", 6)', 'mkdir(directory, 0700)',
                      'O_EXCL | O_CLOEXEC, 0600', 'errno == EINTR', 'complete = false'):
            self.assertIn(token, self.added)

    def test_real_input_exact_size_and_scope(self):
        probe = (ROOT / 'quasar/tools/vk-bcn-pattern-probe.c').read_text()
        self.assertIn('getenv("BCN_INPUT_BLOCKS")', probe)
        self.assertIn('if (!cuphead_size || format != VK_FORMAT_BC3_UNORM_BLOCK) exit(2)', probe)
        self.assertIn('bytes != 524288 || extra != EOF || error || closed', probe)

    def test_addon_not_production_patch(self):
        series = (ROOT / 'quasar/scripts/verify-mesa-series.py').read_text()
        self.assertNotIn('upload-capture.patch', series)
        addon = (ROOT / 'quasar/scripts/verify-diag-addon.py').read_text()
        self.assertIn('is pinned to production 0001-0039', addon)
        meta = json.loads((ROOT / 'packages/quasar940-adrenotools/cuphead-upload1/meta.json').read_text())
        self.assertIn('diagnostic', meta['name'])
        self.assertIn('not a visual fix', meta['description'])

    def test_runners_refuse_game_and_unsafe_alias(self):
        runner = (ROOT / 'quasar/scripts/run-cuphead-name-ab.sh').read_text()
        self.assertIn('[C]uphead.exe', runner)
        self.assertIn('legacy|core', runner)
        self.assertIn('STOP counters_changed=1', runner)
        self.assertIn('timeout -s KILL 30', runner)
        self.assertIn("*[!a-zA-Z0-9_-]*", runner)

    def test_async_upload_is_opt_in_and_handoff_bounded(self):
        probe = (ROOT / 'quasar/tools/vk-bcn-pattern-probe.c').read_text()
        scenes = (ROOT / 'quasar/tools/vk-scenes.c').read_text()
        upload = (ROOT / 'quasar/tools/vk-async-upload.inc').read_text()
        self.assertIn('getenv("BCN_UPLOAD_QUEUE")', probe)
        self.assertIn('strcmp(async_upload, "compute") || strcmp(argv[4], "cuphead")', probe)
        self.assertIn('probe_async_upload ? 2 : 1', scenes)
        self.assertIn('ownership=exclusive semaphore=1', upload)
        self.assertIn('probe_wait_fences(dev, 1, &fence, VK_TRUE, 15000000000ull)', upload)
        self.assertIn('getenv("BCN_UPLOAD_OFFSET")', probe)
        self.assertIn('chosen > 16777216 || chosen % bytes', probe)

    def test_image_state_and_tiled_mapping_are_bounded_opt_ins(self):
        probe = (ROOT / 'quasar/tools/vk-bcn-pattern-probe.c').read_text()
        scenes = (ROOT / 'quasar/tools/vk-scenes.c').read_text()
        for token in ('BCN_IMAGE_PADDING', 'BCN_IMAGE_MUTABLE',
                      'BCN_IMAGE_TRANSFER_SRC', 'BCN_UPLOAD_BATCH', 'BCN_DUMP_TILED',
                      'count > 7', 'count < 1 || count > 4',
                      'unsigned batch_count = 1', 'probe_image_memory_required = 0'):
            self.assertIn(token, probe)
        self.assertIn('if (dump_tiled && (!cuphead_size || format != VK_FORMAT_BC3_UNORM_BLOCK)) exit(2)', probe)
        self.assertIn('if (dump_tiled) probe_image_memory_required = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT', probe)
        self.assertIn('static VkMemoryPropertyFlags probe_image_memory_required;', scenes)
        self.assertIn('mem_alloc(req, probe_image_memory_required, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)', scenes)

    def test_draw_addon_is_private_read_only_diagnostic(self):
        patch = (ADDON.parent / 'draw-capture.patch').read_text(encoding='utf-8')
        added = '\n'.join(line[1:] for line in patch.splitlines()
                          if line.startswith('+') and not line.startswith('+++'))
        for token in ('AC_XCLIPSE_940', 'CUPHEAD_DRAW_CAPTURE', 'PROT_READ',
                      'O_EXCL', '0600', 'ac_drm_bo_wait_for_idle'):
            self.assertIn(token, added)
        for token in ('vkQueueSubmit(', 'radeon_emit(', 'PROT_WRITE'):
            self.assertNotIn(token, added)
        verifier = (ROOT / 'quasar/scripts/verify-diag-addon.py').read_text()
        self.assertIn('cuphead-draw1', verifier)


if __name__ == '__main__':
    unittest.main()
