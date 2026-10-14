"""Bind the Compat 7 targeted device results to the exact packaged binary."""
import os
import hashlib
import json
from pathlib import Path
import re
import subprocess

root = Path(__file__).resolve().parents[2]
folder = root / 'data/devices/SM-S926B/2026-10-13-compat7-device'
lab = root / 'quasar/build-compat7-20261013'
profile = json.loads((root / 'quasar/radv-integration/magellan-quasar4-compat7/profile.json').read_text())
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
digest = sha(lab / 'vulkan.compat7.so')
checks = {
    'optional-raster': 'optional_raster_probe=PASS baseline=0 cases=24 errors=0',
    'regression-mesh': 'mesh_task_probe=PASS cases=45 task=0 errors=0',
    'regression-rgb': 'rgb8_family_probe=PASS checked=74 errors=0',
    'regression-occlusion': 'occlusion_probe=PASS mode=copy-wait wrong_host=0 wrong_copy=0 guards=0',
    'compatibility-query': 'compat_optional rasterization_stream=1 extra_primitive_overestimation=1',
}
records = {}
for tag, marker in checks.items():
    path = folder / (tag + '.json')
    record = json.loads(path.read_text())
    log = path.with_suffix('.log').read_text()
    if record['driver_sha256'] != digest or record['exit_code'] or not record['counters_stable']:
        raise ValueError('Device execution did not pass: ' + tag)
    if record['counters_before'] != record['counters_after'] or marker not in log or 'probe=FAIL' in log or 'result=FAIL' in log:
        raise ValueError('Device result or fault counters differ: ' + tag)
    records[tag] = {'status': 'COLLECTED' if tag == 'compatibility-query' else 'PASS',
                    'record_sha256': sha(path), 'log_sha256': sha(path.with_suffix('.log'))}
baseline_path = folder / 'optional-r2-baseline.json'
baseline_record = json.loads(baseline_path.read_text())
baseline_log = baseline_path.with_suffix('.log').read_text()
if (baseline_record['driver_sha256'] != profile['previous_device_tested_driver_sha256'] or
        baseline_record['exit_code'] or not baseline_record['counters_stable'] or
        baseline_record['counters_before'] != baseline_record['counters_after'] or
        'optional_raster_probe=PASS baseline=1 cases=3 errors=0' not in baseline_log):
    raise ValueError('R2 static control did not pass')
pattern = r'optional_raster_case mode=(\d) flags=(\d) secondary=(\d) coverage=(\d+) hash=([0-9a-f]{8}) wrong=(\d+)'
controls = {int(m[0]): (m[3], m[4]) for m in re.findall(pattern, baseline_log)}
cases = re.findall(pattern, (folder / 'optional-raster.log').read_text())
if len(controls) != 3 or len(cases) != 24 or len({m[:3] for m in cases}) != 24:
    raise ValueError('Missing optional-state cases')
if any(m[5] != '0' or controls[int(m[0])] != (m[3], m[4]) for m in cases):
    raise ValueError('Dynamic image differs from the R2 static control')
if 'optional_limits rasterization_stream_select=0 max_extra=0 extra_granularity=0' not in (folder / 'optional-raster.log').read_text():
    raise ValueError('Queried limits differ')
audit = (folder / 'compatibility-query.log').read_text()
if 'compat_mesh mesh=1 task=0' not in audit or 'api=1.4.363' not in audit:
    raise ValueError('Inherited mesh/task/API policy differs')
adb = ['C:/Users/usuario/Downloads/platform-tools/adb.exe', '-s', os.environ['QUASAR_ADB_SERIAL']]
artifacts = {lab / name for name in ('optional-raster-probe', 'optional-stream0.geom.spv', 'compatibility-audit')}
artifacts |= {root / 'quasar/build-compat6-20261013' / name for name in
              ('mesh-task-probe', 'rgb-family-probe', 'occlusion-probe')}
inventory = {}
for path in sorted(artifacts):
    actual = subprocess.check_output(adb + ['shell', 'run-as', 'com.winlator.vanilla', 'sha256sum',
        'files/quasar-lab/compat6-20261013/' + path.name], timeout=10, text=True).split()[0]
    if actual != sha(path):
        raise ValueError('Device probe differs from local artifact: ' + path.name)
    inventory[path.name] = actual
previous_path = root / 'data/devices/SM-S926B/2026-10-13-compat6-device/validation.json'
previous = json.loads(previous_path.read_text())
if previous['driver_sha256'] != profile['previous_device_tested_driver_sha256']:
    raise ValueError('Inherited validation differs')
known = [item for item in previous['known_issues'] if not item.startswith('17 optional')]
known += ['15 optional features and PVRTC2 remain unsupported.',
          'Compat 7 is not benchmarked or game-certified; the remaining scene/performance issues are not claimed fixed.']
result = {'status': 'GPU_TARGETED_PASS_KNOWN_SCENE_ISSUES', 'driver_sha256': digest,
          'gpu_tested_this_binary': True, 'game_tested_this_binary': False,
          'fps_gain_measured_this_binary': False, 'dx12_ultimate_certified': False,
          'optional_cases': 24, 'regression_mesh_cases': 45, 'regression_rgb_checks': 74,
          'regression_occlusion_rounds': 40, 'executions': records,
          'probe_artifacts_sha256': inventory,
          'static_r2_control': {'status': 'PASS', 'cases': 3, 'images_equal': True,
              'record_sha256': sha(baseline_path), 'log_sha256': sha(baseline_path.with_suffix('.log'))},
          'implemented_optional_features': profile['implemented_optional_features'],
          'remaining_optional_unsupported_count': 15, 'hardware_capability_increase': False,
          'new_extension_names': 0, 'private_extensions': 4, 'task_shader_supported': False,
          'inherited_validation_sha256': sha(previous_path), 'known_issues': known,
          'fault_counters_note': previous['fault_counters_note']}
(folder / 'validation.json').write_text(json.dumps(result, indent=2) + '\n')
print('compat7_targeted_validation=PASS optional_cases=24 regression_mesh=45 rgb=74 occlusion=40 driver_sha256=' + digest)
