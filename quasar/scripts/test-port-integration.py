"""Compare actual device/cache/BO integration against a saved source-profile baseline."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--baseline', type=Path, required=True)
p.add_argument('--zig', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
a.output.mkdir(parents=True, exist_ok=False)
inputs = {}

def read(name, prior=False):
    path = (a.baseline if prior else root) / name
    data = path.read_bytes().replace(b'\r\n', b'\n')
    inputs[('baseline/' if prior else '') + name] = hashlib.sha256(data).hexdigest()
    return data.decode()

def function(text, signature):
    start = text.index(signature)
    opening = text.index('{', start)
    depth, cursor = 1, opening + 1
    while depth:
        depth += (text[cursor] == '{') - (text[cursor] == '}')
        cursor += 1
    return text[start:cursor]

def declaration(text, start):
    begin = text.index(start)
    return text[begin:text.index(';', begin) + 1]

def field(text, name):
    match = re.search(r'\.' + name + r'\s*=\s*([^,\n]+),', text)
    assert match, name
    return '.' + name + ' = ' + match[1] + ','

parts = {}
for prior, label in [(True, 'baseline'), (False, 'candidate')]:
    device = read('mesa/src/amd/vulkan/radv_physical_device.c', prior)
    cache = read('mesa/src/util/disk_cache_os.c', prior)
    bo = read('mesa/src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c', prior)
    gpu = read('mesa/src/amd/common/ac_gpu_info.c', prior)
    parts[label + '_drm'] = function(device, 'VkResult\ncreate_drm_physical_device(').replace('create_drm_physical_device(', label + '_drm(', 1)
    parts[label + '_cache'] = function(cache, 'bool\ndisk_cache_enabled(').replace('disk_cache_enabled(', label + '_cache(', 1)
    parts[label + '_park'] = function(bo, 'static bool\nquasar_park_command_bo(').replace('quasar_park_command_bo(', label + '_park(', 1)
    signature = 'static struct radv_amdgpu_winsys_bo *' if prior else 'static bool'
    parts[label + '_reuse'] = function(bo, signature + '\nquasar_reuse_command_bo(').replace('quasar_reuse_command_bo(', label + '_reuse(', 1)
    fs = function(device, 'static void\nradv_physical_device_get_features(')
    textures = ['textureCompressionBC', 'textureCompressionETC2', 'textureCompressionASTC_LDR']
    geom = ['NV_geometry_shader_passthrough', 'NV_viewport_array2', 'NV_viewport_swizzle']
    cap_decl = '' if prior else declaration(fs, 'const unsigned texture_caps =')
    parts[label + '_features'] = 'static struct texture_features ' + label + '_features(struct radv_physical_device *pdev) {\n' + cap_decl + '\nreturn (struct texture_features){' + '\n'.join(field(fs, n) for n in textures) + '};\n}'
    parts[label + '_geometry'] = 'static struct geometry_features ' + label + '_geometry(void) { return (struct geometry_features){' + '\n'.join(field(device, n) for n in geom) + '}; }'
    body = function(gpu, 'void\nac_fill_tiling_info(')
    begin, end = body.index('info->mc_arb_ramcfg'), body.index('info->num_tile_pipes')
    parts[label + '_tiling'] = 'static void ' + label + '_tiling(struct radeon_info *info, struct tiling_info *amdinfo) {\n' + body[begin:end] + '\n}\n}'
    identify = function(gpu, 'bool\nac_identify_chip(')
    begin, end = identify.index('case FAMILY_VGH:'), identify.index('case FAMILY_RMB:')
    selector = 'device_info->family' if prior else 'quasar_device_identification_family(device_info->family, QUASAR_DRM_FAMILY_SGPU, FAMILY_VGH)'
    parts[label + '_identify'] = 'static unsigned ' + label + '_identify(struct kernel_identity *device_info) { struct identity out = {CHIP_UNKNOWN}, *info = &out; switch (' + selector + ') {\n' + identify[begin:end] + '\ndefault: break; } return out.family; }'
    if prior:
        imported = '\n'.join(declaration(bo, s) for s in ['bo->base.use_global_list = false', 'bo->base.imported = true'])
        resident = declaration(bo, 'bo->base.is_local = quasar_import_kernel_resident')
        parts[label + '_import'] = 'static void baseline_import(struct radv_amdgpu_winsys_bo *bo, struct radv_amdgpu_winsys *ws, bool dma) {\n' + imported + '\nif (dma) { ' + resident + ' } }'
    else:
        helper = function(bo, 'static void\nquasar_initialize_imported_bo(')
        user = declaration(bo, 'quasar_initialize_imported_bo(&bo->base, false)')
        dma = declaration(bo, 'quasar_initialize_imported_bo(&bo->base, quasar_import_kernel_resident')
        parts[label + '_import'] = helper + '\nstatic void candidate_import(struct radv_amdgpu_winsys_bo *bo, struct radv_amdgpu_winsys *ws, bool dma) { if (dma) { ' + dma + ' } else { ' + user + ' } }'

winsys = read('mesa/src/amd/vulkan/radv_radeon_winsys.h')
enums = '\n'.join(winsys[winsys.index('enum ' + n):winsys.index('};', winsys.index('enum ' + n)) + 2] for n in ['radeon_bo_domain', 'radeon_bo_flag'])
template = read('quasar/tests/port-integration-host.c.in')
source = template.replace('@ENUMS@', enums + '\n#define FAMILY_MGFX QUASAR_DRM_FAMILY_SGPU\n').replace('@FUNCTIONS@', '\n\n'.join(parts.values()))
assert '@FUNCTIONS@' not in source
path = a.output / 'integration.c'
path.write_text(source, encoding='utf-8', newline='\n')
records = []
for android in [0, 1]:
    for disabled in [0, 1]:
        for virtio in [0, 1]:
            label = f'android{android}-disabled{disabled}-virtio{virtio}'
            binary = a.output / (label + '.exe')
            command = [str(a.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
                       '-DDETECT_OS_ANDROID=' + str(android),
                       '-I' + str(root / 'quasar/include'), '-I' + str(root / 'mesa/include'),
                       '-I' + str(root / 'mesa/src/amd/common'), '-I' + str(root / 'mesa/src/amd/addrlib/src'),
                       *(['-DSHADER_CACHE_DISABLE_BY_DEFAULT'] if disabled else []),
                       *(['-DHAVE_AMDGPU_VIRTIO'] if virtio else []), str(path), '-o', str(binary)]
            build = subprocess.run(command, capture_output=True, text=True)
            (a.output / (label + '-build.log')).write_text(build.stdout + build.stderr)
            if build.returncode:
                raise RuntimeError(build.stderr)
            run = subprocess.run([str(binary)], capture_output=True, text=True)
            (a.output / (label + '.log')).write_text(run.stdout + run.stderr)
            if run.returncode or not run.stdout.startswith('PASS '):
                raise RuntimeError(run.stdout + run.stderr)
            records.append({'configuration': label, 'status': 'PASS', 'result': run.stdout.strip(),
                            'binary_sha256': hashlib.sha256(binary.read_bytes()).hexdigest()})
            print(label + ' ' + run.stdout.strip(), flush=True)
for name in ['quasar_device_contract.h', 'quasar_gpu_policy.h', 'quasar_cache_policy.h', 'quasar_bo_pool.h']:
    read('quasar/include/' + name)
read('quasar/scripts/test-port-integration.py')
(a.output / 'summary.json').write_text(json.dumps({'status': 'PASS', 'gpu_work_submitted': False,
    'method': 'Actual baseline/current function bodies and capability expressions with mocked external dependencies; actual AMD family ranges and BO flag enums.',
    'records': records, 'inputs_lf_sha256': inputs, 'generated_source_sha256': hashlib.sha256(path.read_bytes()).hexdigest()}, indent=2) + '\n', encoding='utf-8', newline='\n')
