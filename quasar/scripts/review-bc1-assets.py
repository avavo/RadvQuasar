"""Compare private BC1 texture payloads with Samsung without changing an app."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import shlex
import subprocess
import time

p = argparse.ArgumentParser(description=__doc__)
for name in ['adb', 'build', 'driver', 'cases', 'assets', 'output']:
    p.add_argument('--' + name, type=Path, required=True)
p.add_argument('--app', default='com.winlator.vanilla')
p.add_argument('--lab', required=True)
a = p.parse_args()
if not re.fullmatch(r'[\w.]+', a.app) or not re.fullmatch(r'[a-z0-9-]+', a.lab):
    p.error('Invalid app/lab')
a.output.mkdir(parents=True, exist_ok=False)
sha = lambda data: hashlib.sha256(data).hexdigest()
spec = importlib.util.spec_from_file_location('bc123', Path(__file__).with_name('review-bc123-device.py'))
review = importlib.util.module_from_spec(spec)
spec.loader.exec_module(review)
cases = [row for row in json.loads(a.cases.read_bytes()) if row['format'] in ['bc1', 'bc1rgb', 'bc1s', 'bc1rgbs']]
if not cases or len({row['tag'] for row in cases}) != len(cases):
    raise RuntimeError('Empty or duplicate asset cases')
base = '/data/user/0/' + a.app + '/files/quasar-lab/' + a.lab

def call(*args):
    return subprocess.check_output([str(a.adb), *args], timeout=45)

def shell(script):
    return subprocess.run([str(a.adb), 'shell', '-T', 'run-as', a.app, 'sh'], input=script.encode(), capture_output=True, timeout=90)

def idle():
    names = call('shell', 'ps', '-A', '-o', 'NAME').decode(errors='replace')
    if re.search(r'wineserver|re2\.exe|RDR2\.exe|Cuphead\.exe|com\.faux\.vktest:run', names, re.I):
        raise RuntimeError('Concurrent game/benchmark; no GPU work submitted')

def battery():
    text = call('shell', 'dumpsys', 'battery').decode(errors='replace')
    match = re.search(r'^\s*temperature:\s*(\d+)', text, re.M)
    if not match: raise RuntimeError('Battery temperature unavailable')
    return int(match[1]) / 10

idle()
result = shell('set -e\ntest ! -e ' + shlex.quote(base) + '\nmkdir -p ' + shlex.quote(base) + '\n')
if result.returncode: raise RuntimeError('Lab creation failed')

def stage(path, name, expected):
    if not re.fullmatch(r'[\w.-]+', name) or name.startswith('.'): raise RuntimeError('Invalid artifact name')
    if sha(path.read_bytes()) != expected: raise RuntimeError('Input hash differs: ' + name)
    temp = '/data/local/tmp/' + a.lab + '-' + name
    call('push', str(path), temp)
    call('shell', 'run-as', a.app, 'cp', temp, base + '/' + name)
    call('shell', 'run-as', a.app, 'chmod', '700', base + '/' + name)
    if call('shell', 'run-as', a.app, 'sha256sum', base + '/' + name).decode().split()[0] != expected:
        raise RuntimeError('Staged input differs: ' + name)

build_manifest = json.loads((a.build / 'build-manifest.json').read_text(encoding='utf-8-sig'))
artifacts = {}
for row in build_manifest['outputs']:
    stage(a.build / row['name'], row['name'], row['sha256'])
    artifacts[row['name']] = row['sha256']
driver = sha(a.driver.read_bytes())
stage(a.driver, 'vulkan.quasar.so', driver)
wrapper_config = a.output / 'wrapper-loader.json'
wrapper_config.write_text(json.dumps({'file_format_version': '1.0.0', 'ICD': {'api_version': '1.3.289',
    'library_path': '/data/user/0/' + a.app + '/files/imagefs/usr/lib/libvulkan_wrapper.so'}}))
stage(wrapper_config, wrapper_config.name, sha(wrapper_config.read_bytes()))
call('shell', 'run-as', a.app, 'mkdir', '-p', base + '/empty-implicit')
apk = call('shell', 'pm', 'path', a.app).decode().splitlines()[0].removeprefix('package:')
hooks = apk.rsplit('/', 1)[0] + '/lib/arm64'
for row in cases:
    if not re.fullmatch(r'[\w-]+', row['tag']) or not (0 < row['width'] <= 4096 and 0 < row['height'] <= 4096):
        raise RuntimeError('Invalid asset dimensions/tag')
    path = (a.assets / row['filename']).resolve()
    if path.parent != a.assets.resolve(): raise RuntimeError('Asset escapes input directory')
    expected_bytes = ((row['width'] + 3) // 4) * ((row['height'] + 3) // 4) * 8
    if path.stat().st_size != expected_bytes: raise RuntimeError('Incorrect BC1 payload length')
    stage(path, row['filename'], row['blocks_sha256'])

records = []
for row in cases:
    pixels = []
    sources = []
    for side in ['stock', 'candidate', 'wrapper']:
        idle()
        heat = battery()
        while heat >= 42:
            print('BATTERY_PAUSE', heat, flush=True)
            time.sleep(20)
            heat = battery()
        idle()
        output = base + '/' + side + '/' + row['tag']
        env = {'LD_LIBRARY_PATH': '/data/user/0/' + a.app + '/files/imagefs/usr/lib:/system/lib64',
               'LD_PRELOAD': '/system/lib64/libcrypto.so', 'RADV_XCLIPSE_ADPF': '0',
               'QUASAR_LOG': '0', 'QUASAR_DIAG': '0', 'MESA_SHADER_CACHE_DISABLE': 'true',
               'TMPDIR': output, 'BCN_INPUT_BLOCKS': base + '/' + row['filename'],
               'BCN_ASSET_SIZE': str(row['width']) + 'x' + str(row['height'])}
        if side != 'stock': env['BCN_REFERENCE_DIR'] = base + '/stock/' + row['tag']
        library = 'loader:/system/lib64/libvulkan.so' if side == 'stock' else base + '/vulkan.quasar.so'
        if side == 'wrapper':
            library = 'loader:/data/user/0/' + a.app + '/files/imagefs/usr/lib/libvulkan.so'
            env.update(ADRENOTOOLS_DRIVER_PATH=base + '/', ADRENOTOOLS_DRIVER_NAME='vulkan.quasar.so',
                ADRENOTOOLS_HOOKS_PATH=hooks, DISABLE_BCN_COMPUTE='1', WRAPPER_EMULATE_BCN='0',
                WRAPPER_LOG_LEVEL='error', WRAPPER_VK_VERSION='1.3', VK_ICD_FILENAMES=base + '/wrapper-loader.json',
                VK_LAYER_PATH=base + '/empty-implicit', VK_IMPLICIT_LAYER_PATH=base + '/empty-implicit')
        command = [base + '/vk-bcn-pattern-probe', library, base, row['format'], 'tight', 'core']
        before = call('shell', 'cat', '/sys/kernel/gpu/gpu_info')
        run = shell('set -e\nmkdir -p ' + shlex.quote(output) + '\ncd ' + shlex.quote(base) + '\n' +
                    shlex.join(['env', *[k + '=' + v for k, v in env.items()], 'timeout', '-s', 'KILL', '60', *command]) + '\n')
        log = run.stdout + run.stderr
        stem = side + '-' + row['tag']
        (a.output / (stem + '.log')).write_bytes(log)
        after = call('shell', 'cat', '/sys/kernel/gpu/gpu_info')
        idle()
        if before != after or run.returncode not in ([0, 1] if side == 'stock' else [0]):
            raise RuntimeError('Failed asset comparison: ' + stem)
        data = call('exec-out', 'run-as', a.app, 'cat', output + '/' + row['format'] + '-tight.rgba')
        info = review.inspect_result(log.decode(errors='replace'), data, row['format'], 'tight', side == 'stock', side == 'wrapper')
        if info['size'] != [row['width'], row['height']]: raise RuntimeError('Asset readback dimensions differ')
        pixels.append(data)
        (a.output / (stem + '.rgba')).write_bytes(data)
        record = {'case': row['tag'], 'side': side, 'driver_sha256': driver if side != 'stock' else None,
                  'probe_sha256': artifacts['vk-bcn-pattern-probe'], 'blocks_sha256': row['blocks_sha256'],
                  'exit': run.returncode, 'fault_counters_stable': True, 'concurrent_workload': False,
                  'battery_before_c': heat, 'battery_pause_c': 42, 'result': info, 'log_sha256': sha(log)}
        path = a.output / (stem + '.json')
        path.write_text(json.dumps(record, indent=2) + '\n')
        sources.append({'name': stem, 'record_sha256': sha(path.read_bytes()), 'log_sha256': sha(log), 'rgba_sha256': sha(data)})
    if any(value != pixels[0] for value in pixels[1:]): raise RuntimeError('Asset differs from Samsung: ' + row['tag'])
    records.append({'case': row['tag'], 'format': row['format'], 'width': row['width'], 'height': row['height'],
                    'source_mip': row['mip'], 'blocks_sha256': row['blocks_sha256'], 'status': 'PAIRED_EQUAL',
                    'compared_components': len(pixels[0]), 'different_components': 0, 'sources': sources})
    print('BC1_ASSET_PAIR_PASS', row['tag'], flush=True)
(a.output / 'summary.json').write_text(json.dumps({'status': 'PASS', 'driver_sha256': driver, 'pairs': len(records),
    'candidate_paths': ['direct', 'installed_wrapper_external_bcn_emulation_disabled'], 'comparisons': 2 * len(records),
    'actual_private_game_assets': True, 'game_draws_reproduced': False, 'shader_binding_cause_established': False,
    'source_cases_sha256': sha(a.cases.read_bytes()), 'probe_artifacts_sha256': artifacts, 'records': records}, indent=2) + '\n')
print('BC1_ASSETS_COMPLETE', len(records), flush=True)
