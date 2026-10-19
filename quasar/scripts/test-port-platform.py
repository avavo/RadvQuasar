"""Compare actual platform adapters with the preceding pinned sources."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--baseline', type=Path, required=True)
p.add_argument('--zig', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
a.output.mkdir(parents=True, exist_ok=False)
inputs = {}

def read(name, old=False):
    data = ((a.baseline if old else root) / name).read_bytes().replace(b'\r\n', b'\n')
    inputs[('baseline/' if old else '') + name] = hashlib.sha256(data).hexdigest()
    return data.decode()

def function(text, signature):
    begin = text.index(signature)
    start = text.index('{', begin)
    depth, end = 1, start + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[begin:end]

def platform(text):
    return text.replace('#ifdef __ANDROID__', '#if TEST_ANDROID').replace('getenv(', 'fixture_getenv(')

parts = []
for old, label in [(True, 'prior'), (False, 'current')]:
    physical = read('mesa/src/amd/vulkan/radv_physical_device.c', old)
    for name, signature in [('uuid', 'static int\nradv_device_get_cache_uuid('),
                            ('driver', 'static VkDriverId\nradv_xclipse_driver_id('),
                            ('wrapper', 'static bool\nradv_xclipse_wrapper_bc_features('),
                            ('extensions', 'static bool\nradv_quasar_extensions_enabled(')]:
        code = function(physical, signature)
        original = signature.split('\n')[-1][:-1]
        parts.append(platform(code.replace(original + '(', label + '_' + name + '(', 1)))
    begin = physical.index('   /* Honest budget.') if old else physical.index('   if (pdev->info.xclipse_model == AC_XCLIPSE_940)\n      quasar_memory_limit_report')
    end = physical.index('   /* The heapBudget value', begin)
    parts.append('static void ' + label + '_budget(struct radv_physical_device *pdev, const VkPhysicalDeviceMemoryProperties *memory_properties, VkPhysicalDeviceMemoryBudgetPropertiesEXT *memoryBudget) {\n' + platform(physical[begin:end]) + '\n}')
    bo = read('mesa/src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c', old)
    parts.append(function(bo, 'static VkResult\nradv_amdgpu_winsys_bo_make_resident(').replace('radv_amdgpu_winsys_bo_make_resident(', label + '_resident(', 1))

cache = read('quasar/src/quasar_cache_policy.c')
for signature in ['bool\nquasar_cache_platform_fingerprint(', 'void\nquasar_cache_platform_path(']:
    parts.insert(0, platform(function(cache, signature)))
parts.insert(0, platform(function(read('quasar/src/quasar_options.c'), 'size_t\nquasar_read_property(')))
parts.insert(0, function(physical, 'static void\nquasar_uuid_options('))
parts.insert(0, function(physical, 'static void\nparse_hex('))
parts.append(function(read('quasar/src/quasar_diagnostics.c'), 'void\nquasar_profile_frame('))
parts.append(function(read('quasar/src/quasar_nir_raster.c'), 'bool\nquasar_nir_prepare_interfaces('))
parts.append(function(read('quasar/include/quasar_vk_sync.h'), 'static inline VkResult\nquasar_vk_sync_wait_many('))
for name in ['quasar/include/quasar_memory_pressure.h', 'quasar/include/quasar_memory_layout.h',
             'quasar/include/quasar_sync_policy.h', 'quasar/src/quasar_sync_policy.c',
             'mesa/src/amd/vulkan/radv_magellan_budget.h']:
    read(name)
template = read('quasar/tests/port-platform-host.c.in')
source = template.replace('@FUNCTIONS@', '\n\n'.join(parts))
generated = a.output / 'platform-host.c'
generated.write_text(source, encoding='utf-8', newline='\n')
records = []
for android in [0, 1]:
    binary = a.output / ('platform-' + str(android) + '.exe')
    command = [str(a.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
        '-Wno-unused-function', '-DTEST_ANDROID=' + str(android), '-DDETECT_OS_ANDROID=' + str(android),
        '-I' + str(root / 'quasar/include'), '-I' + str(root / 'mesa/include'),
        '-I' + str(root / 'mesa/src/amd/vulkan'), str(generated), str(root / 'quasar/src/quasar_sync_policy.c'), '-o', str(binary)]
    build = subprocess.run(command, capture_output=True, text=True)
    (a.output / ('build-' + str(android) + '.log')).write_text(build.stdout + build.stderr)
    if build.returncode:
        raise RuntimeError(build.stderr)
    run = subprocess.run([str(binary)], capture_output=True, text=True)
    (a.output / ('run-' + str(android) + '.log')).write_text(run.stdout + run.stderr)
    if run.returncode:
        raise RuntimeError(run.stdout + run.stderr)
    records.append({'android': android, 'status': 'PASS', 'result': run.stdout.strip(),
                    'binary_sha256': hashlib.sha256(binary.read_bytes()).hexdigest()})
    print(run.stdout.strip(), flush=True)
result = {'status': 'PASS', 'gpu_work_submitted': False, 'records': records, 'inputs_sha256': inputs,
          'limits': ['External platform APIs, property storage and BLAKE3 are simulated; cache input bytes are compared.',
                     'Actual NIR pass implementations are covered separately by the raster/NIR suite.']}
(a.output / 'summary.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
