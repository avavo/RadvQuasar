import importlib.util
import json
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location('extension_audit', ROOT / 'quasar/scripts/compare-extension-audit.py')
audit = importlib.util.module_from_spec(spec)
spec.loader.exec_module(audit)
inventory_spec = importlib.util.spec_from_file_location('extension_inventory', ROOT / 'quasar/scripts/audit-extension-registry.py')
inventory_audit = importlib.util.module_from_spec(inventory_spec)
inventory_spec.loader.exec_module(inventory_audit)
series_spec = importlib.util.spec_from_file_location('extension_series', ROOT / 'quasar/scripts/verify-mesa-series.py')
series_audit = importlib.util.module_from_spec(series_spec)
series_spec.loader.exec_module(series_audit)
BEFORE = 'API 1 4 363\nINSTANCE_EXT VK_EXT_debug_report 10\nEXT VK_KHR_maintenance5 1\nFEATURE Core sampleRateShading 1\nFORMAT 0 1 2 3\nQUEUE 0 15 1\ncapability_audit=COLLECTED execution_proven=0\n'
AFTER = BEFORE + 'EXT VK_EXT_debug_marker 4\n'


class ExtensionAuditTests(unittest.TestCase):
    def test_replay_rejects_omitted_modified_header(self):
        with self.assertRaisesRegex(ValueError, 'radv_pipeline.h'):
            series_audit.require_tracked_source_coverage(['src/amd/vulkan/radv_pipeline.h'], ['src/amd/vulkan/radv_pipeline.c'])

    def test_replay_accepts_modified_inputs_in_patch_set(self):
        series_audit.require_tracked_source_coverage(['src/amd/vulkan/radv_pipeline.h'], ['src/amd/vulkan/radv_pipeline.h'])

    def test_replay_covers_inputs_even_if_unchanged_in_final_delta(self):
        series_audit.require_tracked_source_coverage([], ['src/amd/vulkan/radv_pipeline.h'])

    def test_delta_generation_includes_modified_tracked_inputs(self):
        verifier = (ROOT / 'quasar/scripts/verify-mesa-series.py').read_text()
        self.assertIn('paths.update(changed_build_inputs)', verifier)
        self.assertIn('require_tracked_source_coverage(changed_build_inputs, paths)', verifier)

    def test_registry_inventory_is_not_execution_proof(self):
        registry = b'<registry><extensions><extension name="VK_KHR_maintenance5" type="device" supported="vulkan"><require><feature struct="P" name="maintenance5"/><command name="vkExample"/></require></extension><extension name="VK_EXT_debug_marker" type="device" supported="vulkan"/></extensions></registry>'
        result = inventory_audit.inventory(registry, AFTER, BEFORE)
        self.assertEqual(result['direct_not_wrapper'], ['VK_EXT_debug_marker'])
        self.assertFalse(result['extensions']['VK_EXT_debug_marker']['execution_proven'])
        self.assertEqual(result['extensions']['VK_KHR_maintenance5']['commands'], ['vkExample'])
        self.assertEqual(result['extensions']['VK_KHR_maintenance5']['features'], [{'struct': 'P', 'name': 'maintenance5'}])

    def test_registry_inventory_rejects_unknown_advertisement(self):
        registry = b'<registry><extensions><extension name="VK_KHR_maintenance5" type="device" supported="vulkan"/></extensions></registry>'
        with self.assertRaises(ValueError):
            inventory_audit.inventory(registry, AFTER, BEFORE)

    def test_registry_inventory_rejects_missing_extensions(self):
        with self.assertRaises(ValueError):
            inventory_audit.inventory(b'<registry/>', AFTER, BEFORE)

    def test_registry_inventory_rejects_duplicate_definitions(self):
        item = '<extension name="VK_KHR_maintenance5" type="device" supported="vulkan"/>'
        with self.assertRaises(ValueError):
            inventory_audit.inventory(('<registry><extensions>' + item * 2 + '</extensions></registry>').encode(), BEFORE, BEFORE)

    def test_private_android_interface_not_application_extension(self):
        registry = b'<registry><extensions><extension name="VK_KHR_maintenance5" type="device" supported="vulkan"/><extension name="VK_ANDROID_native_buffer" type="device" supported="disabled"/></extensions></registry>'
        result = inventory_audit.inventory(registry, BEFORE + 'EXT VK_ANDROID_native_buffer 8\n', BEFORE)
        self.assertTrue(result['extensions']['VK_ANDROID_native_buffer']['private_loader_interface'])
        self.assertEqual(result['direct_not_wrapper'], ['VK_ANDROID_native_buffer'])

    def test_exact_addition(self):
        result = audit.compare(BEFORE, AFTER, ['VK_EXT_debug_marker'])
        self.assertEqual(result['added'], {'VK_EXT_debug_marker': 4})
        self.assertEqual(result['after_device_extensions'], 2)
        self.assertFalse(result['execution_proven'])

    def test_reordered_records_allowed(self):
        self.assertEqual(audit.compare(BEFORE, '\n'.join(reversed(AFTER.splitlines())), ['VK_EXT_debug_marker'])['status'], 'PASS')

    def test_duplicate_rejected(self):
        with self.assertRaises(ValueError):
            audit.parse(AFTER + 'EXT VK_EXT_debug_marker 4\n')

    def test_truncated_audit_rejected(self):
        with self.assertRaises(ValueError):
            audit.parse(AFTER.replace('capability_audit=COLLECTED execution_proven=0', ''))

    def test_failed_audit_rejected(self):
        with self.assertRaises(ValueError):
            audit.parse(AFTER + 'FAIL test\n')

    def test_feature_changes_rejected(self):
        with self.assertRaises(ValueError):
            audit.compare(BEFORE, AFTER.replace('sampleRateShading 1', 'sampleRateShading 0'), ['VK_EXT_debug_marker'])

    def test_version_changes_rejected(self):
        with self.assertRaises(ValueError):
            audit.compare(BEFORE, AFTER.replace('VK_KHR_maintenance5 1', 'VK_KHR_maintenance5 2'), ['VK_EXT_debug_marker'])

    def test_removed_extension_rejected(self):
        with self.assertRaises(ValueError):
            audit.compare(BEFORE, AFTER.replace('EXT VK_KHR_maintenance5 1\n', ''), ['VK_EXT_debug_marker'])

    def test_unexpected_addition_rejected(self):
        with self.assertRaises(ValueError):
            audit.compare(BEFORE, AFTER + 'EXT VK_EXT_mesh_shader 1\n', ['VK_EXT_debug_marker'])

    def test_missing_expected_addition_rejected(self):
        with self.assertRaises(ValueError):
            audit.compare(BEFORE, BEFORE, ['VK_EXT_debug_marker'])

    def test_only_named_new_field_allowed(self):
        field = 'FEATURE VkPhysicalDevicePipelinePropertiesFeaturesEXT pipelinePropertiesIdentifier 1'
        result = audit.compare(BEFORE, AFTER + field + '\n', ['VK_EXT_debug_marker'], [field])
        self.assertEqual(result['added_capability_records'], [field])
        with self.assertRaises(ValueError):
            audit.compare(BEFORE, AFTER + field + '\n', ['VK_EXT_debug_marker'])

    def test_missing_named_new_field_rejected(self):
        with self.assertRaises(ValueError):
            audit.compare(BEFORE, AFTER, ['VK_EXT_debug_marker'], ['FEATURE P f 1'])

    def test_changed_limit_rejected(self):
        with self.assertRaises(ValueError):
            audit.compare(BEFORE + 'LIMIT maxViewports 16\n', AFTER + 'LIMIT maxViewports 8\n', ['VK_EXT_debug_marker'])

    def test_pipeline_identifier_implementation_is_feature_gated(self):
        patch = (ROOT / 'quasar/radv-integration/mesa-26.3-devel/extensions-pipeline-properties-20261006/0041-xclipse940-pipeline-properties.patch').read_text()
        self.assertIn('if (device->vk.enabled_features.pipelinePropertiesIdentifier)', patch)
        self.assertIn('p_atomic_inc_return', patch)
        self.assertIn('radv_GetPipelinePropertiesEXT', patch)
        self.assertIn('+++ b/src/amd/vulkan/radv_pipeline.h', patch)
        self.assertIn('+   uint8_t properties_identifier[VK_UUID_SIZE];', patch)
        self.assertIn('memcpy(identifier->pipelineIdentifier, pipeline->properties_identifier, VK_UUID_SIZE)', patch)
        self.assertEqual(patch.count('== AC_XCLIPSE_940'), 2)
        for symbol in ('radv_should_compute_pipeline_hash', 'radv_pipeline_cache', 'radv_cmd_buffer'):
            self.assertNotIn(symbol, patch)
        probe = (ROOT / 'quasar/tools/vk-pipeline-properties-probe.c').read_text()
        for symbol in ('vkQueueSubmit', 'vkQueueSubmit2', 'vkCmdDraw', 'vkCmdDispatch', 'vkCmdTraceRays'):
            self.assertNotIn(symbol, probe)
        self.assertIn('pthread_create', probe)

    def test_only_debug_marker_expression_changed(self):
        patch = (ROOT / 'quasar/radv-integration/mesa-26.3-devel/extensions-debug-marker-20261006/0040-xclipse940-debug-marker.patch').read_text()
        removed = [line for line in patch.splitlines() if line.startswith('-') and not line.startswith('---')]
        added = [line for line in patch.splitlines() if line.startswith('+') and not line.startswith('+++')]
        self.assertEqual(len(removed), 1)
        self.assertEqual(len(added), 2)
        self.assertIn('EXT_debug_marker', removed[0])
        self.assertIn('AC_XCLIPSE_940', added[1])
        self.assertIn('RADV_TRACE_MODE_RGP', added[0])

    def test_known_good_profile_unchanged(self):
        profile = json.loads((ROOT / 'quasar/radv-integration/mesa-26.3-devel/active-profile.json').read_text())
        self.assertEqual(profile['name'], 'perf-restored')
        self.assertEqual(profile['patch_numbers'], list(range(1, 30)) + list(range(33, 40)))
        builder = (ROOT / 'quasar/scripts/build-astc-package.ps1').read_text()
        self.assertIn("[string]$Variant='perf-restored'", builder)
        self.assertIn("$record.profile -ne 'extensions1'", builder)
        self.assertIn("$expectedNumbers=@(1..29) + @(33..40)", builder)
        self.assertIn("$record.tracked_build_input_coverage -ne 'PASS'", builder)
        self.assertIn('$record.patch_sha256.PSObject.Properties[$patch].Value', builder)
        self.assertIn("Properties['src/amd/vulkan/radv_pipeline.h']", builder)

    def test_probe_never_submits(self):
        probe = (ROOT / 'quasar/tools/vk-debug-marker-probe.c').read_text()
        for symbol in ('vkQueueSubmit', 'vkQueueSubmit2', 'vkCmdDraw', 'vkCmdDispatch'):
            self.assertNotIn(symbol, probe)
        for symbol in ('vkDebugMarkerSetObjectNameEXT', 'vkDebugMarkerSetObjectTagEXT',
                       'vkCmdDebugMarkerBeginEXT', 'vkCmdDebugMarkerEndEXT', 'vkCmdDebugMarkerInsertEXT'):
            self.assertIn('DEVICE_PROC(' + symbol + ')', probe)
        self.assertIn('VK_EXT_DEBUG_REPORT_EXTENSION_NAME', probe)
        self.assertIn('VK_ERROR_EXTENSION_NOT_PRESENT', probe)

    def test_barycentric_alias_is_only_advertisement_and_gated(self):
        patch = (ROOT / 'quasar/radv-integration/mesa-26.3-devel/extensions-barycentric-20261006/0042-xclipse940-nv-barycentric-alias.patch').read_text()
        changes = [line for line in patch.splitlines() if line.startswith('+') and not line.startswith('+++')]
        self.assertEqual(len(changes), 1)
        self.assertIn('NV_fragment_shader_barycentric', changes[0])
        self.assertIn('AC_XCLIPSE_940', changes[0])
        self.assertIn('>= GFX10_3', changes[0])

    def test_gpu_runners_guard_processes_and_counters(self):
        for name in ('run-extension-barycentric-device.sh', 'run-extension-scenes-device.sh'):
            runner = (ROOT / 'quasar/scripts' / name).read_text()
            self.assertIn('Cuphead|gta_sa|GTAIV|GTA5|RDR2', runner)
            self.assertIn('/sys/kernel/gpu/gpu_info', runner)
            self.assertIn('cmp -s', runner)
            self.assertIn('timeout -s KILL', runner)
            self.assertIn('STOP: GPU counters changed', runner)
            self.assertIn('[ ! -e "$out" ]', runner)

    def test_barycentric_probe_has_oracle_and_bounded_wait(self):
        probe = (ROOT / 'quasar/tools/vk-barycentric-probe.c').read_text()
        self.assertIn('vkWaitForFences', probe)
        self.assertIn('5000000000', probe)
        self.assertIn('isfinite(actual)', probe)
        self.assertIn('readback.map[256 + bytes + i]', probe)
        self.assertIn('pipeline_compiled=1 gpu_submits=0', probe)
        self.assertIn('VK_NV_FRAGMENT_SHADER_BARYCENTRIC_EXTENSION_NAME', probe)
        self.assertIn('VK_KHR_FRAGMENT_SHADER_BARYCENTRIC_EXTENSION_NAME', probe)


if __name__ == '__main__':
    unittest.main()
