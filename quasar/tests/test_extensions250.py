import importlib.util
import json
import re
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
SERIES_DIR = ROOT / 'quasar/radv-integration/mesa-26.3-devel'
PATCH_0043 = SERIES_DIR / 'extensions-memory-20261006/0043-xclipse940-memory-descriptor-extensions.patch'
PATCH_0044 = SERIES_DIR / 'extensions-batch250-20261006/0044-xclipse940-extensions-batch250.patch'
BASELINE_LOG = ROOT / 'data/devices/SM-S926B/2026-10-06-vulkan-extensions-37/raw/direct-extensions3.log'
EXPECTED = ROOT / 'data/devices/SM-S926B/2026-10-06-vulkan-extensions-250/expected-direct-extensions250.json'

spec = importlib.util.spec_from_file_location('extension_series', ROOT / 'quasar/scripts/verify-mesa-series.py')
series = importlib.util.module_from_spec(spec)
spec.loader.exec_module(series)


def baseline_names():
    return [line.split()[1] for line in BASELINE_LOG.read_text().splitlines() if line.startswith('EXT ')]


def batch_names():
    patch = PATCH_0044.read_text(encoding='utf-8')
    block = patch[patch.index('radv_xclipse_batch250[] = {'):]
    return re.findall(r'"(VK_\w+)"', block[:block.index('};')])


def added_table_entries():
    """Extension-table lines the 0043/0044 patches add, as {name: condition}."""
    entries = {}
    for patch in (PATCH_0043, PATCH_0044):
        for line in patch.read_text(encoding='utf-8').splitlines():
            match = re.match(r'^\+\s+\.((?:KHR|EXT|AMD|NV|IMG|MSFT|QCOM|SEC|VALVE)_\w+) = (.+),$', line)
            if match:
                entries['VK_' + match.group(1)] = match.group(2)
    return entries


class Extensions250Tests(unittest.TestCase):
    def test_baseline_is_the_measured_226(self):
        self.assertEqual(len(baseline_names()), 226)

    def test_batch_is_24_new_unique_names(self):
        batch = batch_names()
        self.assertEqual(len(batch), 24)
        self.assertEqual(len(set(batch)), 24)
        self.assertFalse(set(batch) & set(baseline_names()))
        self.assertEqual(len(set(batch) | set(baseline_names())), 250)

    def test_every_batch_name_is_added_and_gated_to_xclipse940(self):
        entries = added_table_entries()
        for name in batch_names():
            self.assertIn(name, entries, name)
            self.assertIn('AC_XCLIPSE_940', entries[name], name)

    def test_no_extension_outside_the_batch_is_added(self):
        extra = set(added_table_entries()) - set(batch_names()) - set(baseline_names())
        self.assertEqual(extra, set())

    def test_raw_access_chains_stays_hidden(self):
        # DXVK 2.7 routes every D3D11 SSBO access through it when exposed.
        for patch in (PATCH_0043, PATCH_0044):
            text = patch.read_text(encoding='utf-8')
            self.assertNotIn('NV_raw_access_chains =', text)
            self.assertNotIn('shaderRawAccessChains', text)
            self.assertNotIn('RawAccessChainsNV = true', text)

    def test_partitioned_ops_are_waterfall_loops_and_advertised(self):
        text = PATCH_0044.read_text(encoding='utf-8')
        self.assertIn('vtn_build_partitioned_arith', text)
        self.assertIn('nir_read_first_invocation', text)
        self.assertIn('VK_SUBGROUP_FEATURE_PARTITIONED_BIT_NV', text)
        self.assertIn('.GroupNonUniformPartitionedEXT = true', text)

    def test_out_of_order_rasterization_stays_off_on_xclipse(self):
        text = PATCH_0044.read_text(encoding='utf-8')
        self.assertIn('radv_device_physical(device)->info.has_out_of_order_rast &&', text)

    def test_hide_knob_reads_env_and_property(self):
        text = PATCH_0044.read_text(encoding='utf-8')
        self.assertIn('RADV_XCLIPSE_DISABLE_EXTENSIONS', text)
        self.assertIn('debug.radv_xclipse_noext', text)
        self.assertIn('"batch250"', text)

    def test_profile_appends_0044_to_extensions4(self):
        self.assertEqual(series.EXTENSIONS250_SERIES[:-1], series.EXTENSIONS4_SERIES)
        self.assertEqual(series.EXTENSIONS250_SERIES[-1],
                         'extensions-batch250-20261006/0044-xclipse940-extensions-batch250.patch')
        numbers = [int(Path(name).name[:4]) for name in series.EXTENSIONS250_SERIES]
        self.assertEqual(numbers, list(range(1, 30)) + list(range(33, 45)))

    def test_device_enumeration_matches_expectation(self):
        direct = ROOT / 'data/devices/SM-S926B/2026-10-06-vulkan-extensions-250/raw/direct-extensions250.log'
        names = sorted(line.split()[1] for line in direct.read_text(encoding='utf-8').splitlines()
                       if line.startswith('EXT '))
        record = json.loads(EXPECTED.read_text(encoding='utf-8'))
        self.assertEqual(names, sorted(record['names']))

    def test_batch_probe_has_oracle_guards_and_bounded_waits(self):
        probe = (ROOT / 'quasar/tools/vk-batch250-probe.c').read_text(encoding='utf-8')
        self.assertIn('UINT64_C(5000000000)', probe)
        self.assertIn('isnan(fk[i])', probe)
        self.assertIn('fk[j] == fk[i]', probe)
        self.assertIn('mask[i] == 0x76543210u', probe)
        self.assertIn('VK_INCOMPLETE', probe)
        self.assertIn('wrapper_mode', probe)
        for shader in ('batch250-partition', 'batch250-msfill', 'batch250-fmask', 'batch250-cache'):
            self.assertTrue((ROOT / 'quasar/tests/graphics' / (shader + '.comp')).exists(), shader)

    def test_batch_runner_guards_processes_and_counters(self):
        runner = (ROOT / 'quasar/scripts/run-extension-batch250-device.sh').read_text(encoding='utf-8')
        for needle in ('Cuphead|gta_sa|GTAIV|GTA5|RDR2', '/sys/kernel/gpu/gpu_info', 'cmp -s', 'timeout -s KILL',
                       'STOP: GPU counters changed', '[ ! -e "$out" ]', 'run-extension-wrapper.sh'):
            self.assertIn(needle, runner)
        wrapper = (ROOT / 'quasar/scripts/run-extension-wrapper.sh').read_text(encoding='utf-8')
        self.assertIn('wrapper_icd.aarch64.json', wrapper)
        self.assertIn('ADRENOTOOLS_DRIVER_NAME="$driver"', wrapper)

    def test_expectation_record_is_static_not_execution(self):
        record = json.loads(EXPECTED.read_text(encoding='utf-8'))
        self.assertEqual(record['expected_direct_device_extensions'], 250)
        self.assertFalse(record['execution_proven'])
        self.assertEqual(sorted(record['names']), sorted(set(baseline_names()) | set(batch_names())))


if __name__ == '__main__':
    unittest.main()
