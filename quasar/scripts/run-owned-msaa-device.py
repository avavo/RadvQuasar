"""Compare actual MSAA draw/resolve and per-sample pixels with the preceding release."""
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
from datetime import datetime, timezone

root = Path(__file__).resolve().parents[2]
lab = root / 'quasar/build-owned-residual-20261014'
probes = lab / 'msaa-probes'
evidence = root / 'data/devices/SM-S926B/2026-10-14-owned-residual-msaa'
evidence.mkdir(parents=True, exist_ok=True)
adb = str(Path.home() / 'Downloads/platform-tools/adb.exe')
serial = os.environ.get('ANDROID_SERIAL')
if not serial:
    connected = subprocess.check_output([adb, 'devices'], text=True)
    available = [line.split()[0] for line in connected.splitlines()[1:] if line.endswith('\tdevice')]
    available = [item for item in available if subprocess.check_output(
        [adb, '-s', item, 'shell', 'getprop', 'ro.product.model'], text=True).strip() == 'SM-S926B']
    if len(available) != 1:
        raise SystemExit('Select the test device with ANDROID_SERIAL; GPU validation remains pending')
    serial = available[0]
if subprocess.check_output([adb, '-s', serial, 'shell', 'getprop', 'ro.product.model'], text=True).strip() != 'SM-S926B':
    raise SystemExit('This regression suite requires SM-S926B; GPU validation remains pending')
app = 'com.winlator.vanilla'
folder = 'files/quasar-lab/own-residual-20261014'
absolute = '/data/user/0/' + app + '/' + folder
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
build = json.loads((lab / 'driver-build.json').read_text())
previous = root / 'packages/quasar940-adrenotools/quasar4-owned-20261014/vulkan.quasar.so'
assert sha(previous) == '38ec13781b6bbdd238552d5ffdef3ce7aba95ea34ba4f701d38644ad1c4bcb23'
assert sha(lab / 'vulkan.quasar.so') == build['driver_sha256']
manifest = json.loads((probes / 'build.json').read_text())
for name, digest in manifest['inputs'].items(): assert sha(Path(name)) == digest
for name, digest in manifest['outputs'].items(): assert sha(probes / name) == digest

def call(*arguments):
    return subprocess.run([adb, '-s', serial, *arguments], capture_output=True, timeout=55)

def checked(*arguments):
    result = call(*arguments)
    if result.returncode: raise RuntimeError((result.stdout + result.stderr).decode(errors='replace'))
    return result.stdout

def shell(command):
    return checked('shell', 'run-as ' + app + ' sh -c ' + shlex.quote(command))

if sys.argv[1] == 'stage':
    files = {name: probes / name for name in manifest['outputs']}
    files['previous.quasar.so'] = previous
    for name, path in files.items():
        checked('push', str(path), '/data/local/tmp/' + name)
        shell('cp /data/local/tmp/' + name + ' ' + folder + '/' + name + ' && chmod 700 ' + folder + '/' + name)
        assert shell('sha256sum ' + folder + '/' + name).decode().split()[0] == sha(path)
    print('msaa_stage=PASS')
    raise SystemExit(0)

assert shell('sha256sum ' + folder + '/vulkan.quasar.so').decode().split()[0] == build['driver_sha256']
if (evidence / 'STOP_GPU_FAULT.json').exists(): raise SystemExit('GPU counters changed previously')
cases = ['msaa_2x', 'msaa_4x', 'msaa_8x', 'msaa_depth_4x', 'msaa_shading_4x',
         'msaa_mask_4x', 'msaa_cmdresolve_4x', 'msaa_f16_4x', 'msaa_rgbx_2x', 'msaa_rgbx_4x', 'msaa_rgbx_8x']
pairs = []
for case in cases:
    pair_path = evidence / (case + '.json')
    if pair_path.exists():
        prior = json.loads(pair_path.read_text())
        assert prior['driver_sha256'] == build['driver_sha256']
        parent_files = {path.name: path.read_bytes() for path in (evidence / case / 'previous').glob('*.bin')}
        owned_files = {path.name: path.read_bytes() for path in (evidence / case / 'owned').glob('*.bin')}
        assert parent_files == owned_files and len(parent_files) == prior['buffers']
        for side in ['previous', 'owned']:
            record = json.loads((evidence / case / side / 'execution.json').read_text())
            assert record['probe_sha256'] == sha(probes / 'vkscenes') and record['counters_stable']
            assert record['exit_code'] == (0 if prior['status'] == 'PASS' else 3)
        pairs.append(prior)
        print(case + '=' + prior['status'] + ' verified_existing=1', flush=True)
        continue
    attempt = 'attempt2' if (evidence / case).exists() else ''
    sides = []
    for side, driver in [('previous', 'previous.quasar.so'), ('owned', 'vulkan.quasar.so')]:
        output = absolute + '/msaa/' + case + '/' + (attempt + '/' if attempt else '') + side
        shell('mkdir -p ' + output)
        local = evidence / case / attempt / side
        local.mkdir(parents=True, exist_ok=True)
        environment = {'LD_LIBRARY_PATH': '/data/user/0/' + app + '/files/imagefs/usr/lib:/system/lib64',
                       'LD_PRELOAD': '/system/lib64/libcrypto.so', 'RADV_XCLIPSE_ADPF': '0', 'QUASAR_LOG': '0'}
        command = ['./vkscenes', absolute + '/' + driver, absolute, output, case]
        run = 'cd ' + folder + ' && export ' + shlex.join(key + '=' + value for key, value in environment.items())
        run += '; exec timeout -s KILL 45 ' + shlex.join(command)
        before = checked('shell', 'cat /sys/kernel/gpu/gpu_info')
        result = call('shell', 'run-as ' + app + ' sh -c ' + shlex.quote(run))
        after = checked('shell', 'cat /sys/kernel/gpu/gpu_info')
        (local / 'probe.log').write_bytes(result.stdout + result.stderr)
        record = {'utc': datetime.now(timezone.utc).isoformat(), 'exit_code': result.returncode,
                  'driver_sha256': sha(previous) if side == 'previous' else build['driver_sha256'],
                  'source_profile_sha256': None if side == 'previous' else build['source_profile_sha256'],
                  'probe_sha256': sha(probes / 'vkscenes'), 'command': command, 'environment': environment,
                  'counters_before': before.decode(), 'counters_after': after.decode(), 'counters_stable': before == after}
        (local / 'execution.json').write_text(json.dumps(record, indent=2) + '\n')
        if before != after:
            (evidence / 'STOP_GPU_FAULT.json').write_text(json.dumps(record, indent=2))
            raise SystemExit('GPU fault counter changed')
        if result.returncode not in (0, 3):
            print((result.stdout + result.stderr).decode(errors='replace'))
            raise SystemExit(result.returncode)
        names = shell('find ' + output + ' -maxdepth 1 -type f -name ' + shlex.quote('*.bin')).decode().splitlines()
        readbacks = {}
        for path in names:
            name = path.rsplit('/', 1)[-1]
            match = re.search(r'__(\d+)x(\d+)__[^_]+__(\d+)\.bin$', name)
            assert match, name
            pixels = checked('exec-out', 'run-as', app, 'cat', path)
            assert len(pixels) == int(match[1]) * int(match[2]) * int(match[3])
            (local / name).write_bytes(pixels)
            readbacks[name] = pixels
        if result.returncode == 0: assert len(readbacks) == 2, names
        sides.append((result.returncode, readbacks))
    assert sides[0] == sides[1], case + ': previous/owned outputs differ'
    pair = {'scene': case, 'status': 'PASS' if sides[0][0] == 0 else 'SKIP',
            'reason': 'Exact resolved and per-sample bytes' if sides[0][0] == 0 else 'Unsupported on both drivers',
            'driver_sha256': build['driver_sha256'], 'buffers': len(sides[0][1]), 'attempt': attempt}
    pair_path.write_text(json.dumps(pair, indent=2) + '\n')
    pairs.append(pair)
    print(case + '=' + pair['status'] + ' buffers=' + str(pair['buffers']), flush=True)
(evidence / 'validation.json').write_text(json.dumps({'status': 'PASS', 'pairs': pairs,
    'passed_pairs': sum(pair['status'] == 'PASS' for pair in pairs),
    'skipped_pairs': sum(pair['status'] == 'SKIP' for pair in pairs), 'driver_sha256': build['driver_sha256'],
    'counters_stable': True}, indent=2) + '\n')
