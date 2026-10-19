"""Expanded, paired r6/r7 native controls; no app configuration is changed."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import time

ROOT = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--session', type=Path, required=True)
parser.add_argument('--adb', default='adb')
args = parser.parse_args()
session = args.session.resolve()
out = session / 'device'
out.mkdir(exist_ok=False)
adb = [args.adb, '-s', os.environ['QUASAR_ADB_SERIAL']]
remote = '/data/local/tmp/' + session.name
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()


def shell(command):
    return subprocess.check_output([*adb, 'shell', command], timeout=20).decode(errors='replace')


def state():
    activities = shell('dumpsys activity activities')
    for line in activities.splitlines():
        if 'ActivityRecord{' not in line:
            continue
        if 'dev.eden.' in line or ('com.winlator' in line and
                any(tag in line.lower() for tag in ['xserver', 'wineactivity', 'winedesktop'])):
            raise RuntimeError('A game graphics Activity is active')
    for line in shell('ps -A -o STAT,PID,NAME').splitlines()[1:]:
        fields = line.split(None, 2)
        if len(fields) != 3 or fields[0].startswith('Z'):
            continue
        process = fields[2]
        if 'eden_emulator' in process:
            threads = shell('ps -T -p ' + fields[1] + ' -o COMM').lower()
            if any(tag in threads for tag in ['emulation', 'emuthread', 'cpucore', 'gpumain',
                                              'gputhread', 'renderer', 'vulkan']):
                raise RuntimeError('Eden emulation/rendering threads are active')
        elif process.startswith(('com.faux.vktest', 'vk-')) or '.exe' in process.lower():
            raise RuntimeError('Another graphics workload is active: ' + process)
    faults = {k: int(v) for k, v in re.findall(
        r'"(GHG_S|GPF_S|GTO_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"',
        shell('cat /sys/kernel/gpu/gpu_info'))}
    assert len(faults) == 6
    battery = shell('dumpsys battery')
    return {'faults': faults, 'gpu_c': float(shell('cat /sys/kernel/gpu/gpu_tmu').split()[0]),
            'battery_c': int(re.search(r'^\s*temperature:\s*(\d+)', battery, re.M)[1]) / 10,
            'battery_percent': int(re.search(r'^\s*level:\s*(\d+)', battery, re.M)[1])}


assert shell('getprop ro.product.model').strip() == 'SM-S926B'
initial = state()
files = {'parent.so': ROOT / 'quasar/build-port-policy-r6-20261019/vulkan.quasar.so',
         'candidate.so': ROOT / 'quasar/build-port-policy-r7-20261019/vulkan.quasar.so'}
for p in (session / 'probes').iterdir():
    if p.name.startswith('vk-') or p.suffix == '.spv':
        files[p.name] = p
assert files['candidate.so'].is_file() and files['parent.so'].is_file()
assert shell('test ! -e ' + remote + ' && echo fresh').strip() == 'fresh'
shell('mkdir ' + remote)
for name, local in files.items():
    subprocess.run([*adb, 'push', str(local), remote + '/' + name],
                   capture_output=True, check=True, timeout=30)
    assert shell('sha256sum ' + remote + '/' + name).split()[0] == sha(local)
shell('chmod 700 ' + ' '.join(remote + '/' + n for n in files if n.startswith('vk-')))
result = {'status': 'INCOMPLETE', 'device_model': 'SM-S926B', 'games_tested': False,
          'app_driver_selection_changed': False, 'thermal_stop_enabled': False,
          'battery_stop_enabled': False, 'initial': initial,
          'file_sha256': {n: sha(p) for n, p in files.items()},
          'runner_sha256': sha(Path(__file__)), 'pairs': [], 'controls': []}
baseline = {'MESA_SHADER_CACHE_DISABLE': 'true', 'RADV_XCLIPSE_ADPF': '0',
            'QUASAR_LOG': '0', 'QUASAR_DIAG': '0', 'QUASAR_BCN_COMPRESSED': '1',
            'QUASAR_BC5_ASTC': '1', 'QUASAR_BC5_ASTC_3D': '1',
            'QUASAR_BC6H_RGB9E5': '0', 'RADV_XCLIPSE_BC7_ALIAS': '0',
            'RADV_XCLIPSE_BCSNORM_EXACT': '0', 'RADV_XCLIPSE_BC7SRGB_RGBA8': '0'}


def save():
    (out / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')


def run(name, binary, argv, options=None):
    before = state()
    assert before['faults'] == initial['faults']
    env = {**baseline, **(options or {})}
    command = ['timeout', '-s', 'KILL', '30', 'env',
               *[k + '=' + v for k, v in env.items()], remote + '/' + binary, *argv]
    started = time.monotonic()
    process = subprocess.run([*adb, 'shell', shlex.join(command)], capture_output=True, timeout=40)
    log = process.stdout + process.stderr
    (out / (name + '.log')).write_bytes(log)
    after = state()
    record = {'name': name, 'exit_code': process.returncode, 'environment': env,
              'before': before, 'after': after, 'log_sha256': hashlib.sha256(log).hexdigest(),
              'duration_seconds': time.monotonic() - started}
    assert before['faults'] == after['faults'], record
    return record, log.decode(errors='replace')


cases = [(fmt + '-' + variant, fmt, variant, 'core', {})
         for fmt in ['bc4', 'bc4sn', 'bc5', 'bc5sn', 'bc6u', 'bc6s', 'bc7', 'bc7s']
         for variant in ['mip', 'mipbatch', 'array', 'volume', 'blockcopy', 'padded', 'unaligned', 'tiny']]
cases += [('bc5-rg8-' + variant, 'bc5', variant, 'core', {'QUASAR_BC5_ASTC': '0'})
          for variant in ['mipbatch', 'volume']]
cases += [('bc4-r8-mip', 'bc4', 'mip', 'core', {'QUASAR_BCN_COMPRESSED': '0'}),
          ('bc4sn-exact-float', 'bc4sn', 'float', 'core', {'RADV_XCLIPSE_BCSNORM_EXACT': '1'}),
          ('bc6u-rgb9e5-float', 'bc6u', 'float', 'core', {'QUASAR_BC6H_RGB9E5': '1'}),
          ('bc6s-rgb9e5-gated-float', 'bc6s', 'float', 'core', {'QUASAR_BC6H_RGB9E5': '1'})]
cases += [('bc7-alias-' + variant, 'bc7', variant, 'core',
           {'QUASAR_BCN_COMPRESSED': '2', 'RADV_XCLIPSE_BC7_ALIAS': '1'})
          for variant in ['blockcopy', 'multiregion']]
cases += [(fmt + '-' + api, fmt, 'mip', api, {})
          for fmt in ['bc1rgb', 'bc1rgbs', 'bc2s', 'bc3s'] for api in ['legacy', 'core', 'khr']]
cases += [('bc3-async-cuphead', 'bc3', 'cuphead', 'core', {'BCN_UPLOAD_QUEUE': 'compute'})]
save()
for case, fmt, variant, api, options in cases:
    pair = {'case': case, 'format': fmt, 'variant': variant, 'api': api, 'runs': []}
    for label in ['parent', 'candidate']:
        name = label + '-' + case
        destination = remote + '/' + name
        shell('mkdir ' + destination)
        record, text = run(name, 'vk-bcn-pattern-probe',
                           [remote + '/' + label + '.so', remote, fmt, variant, api],
                           {**options, 'TMPDIR': destination})
        lines = [s for s in text.splitlines() if s.startswith('bcn_pattern=')]
        assert record['exit_code'] in [0, 1] and len(lines) == 1, text[-3000:]
        line = lines[0]
        assert 'bcn_queries=PASS ' in text and 'guard_violations=0 ' in line
        assert 'gpu_tested=1 game_tested=0' in line
        assert line.startswith(('bcn_pattern=PASS ', 'bcn_pattern=FAIL ')), line
        cpu_pass = line.startswith('bcn_pattern=PASS ')
        assert record['exit_code'] == (0 if cpu_pass else 1)
        dimensions = re.search(r' size=(\d+)x(\d+) ', line)
        pixels = subprocess.check_output([*adb, 'exec-out', 'cat',
            destination + '/' + fmt + '-' + variant + '.rgba'], timeout=20)
        bpp = 16 if variant == 'float' else 4
        assert len(pixels) == int(dimensions[1]) * int(dimensions[2]) * bpp
        (out / (name + '.rgba')).write_bytes(pixels)
        record.update(result=line, cpu_quality_status='PASS' if cpu_pass else 'FAIL',
                      pixel_sha256=hashlib.sha256(pixels).hexdigest(), pixel_bytes=len(pixels))
        pair['runs'].append(record)
    first, second = pair['runs']
    pair['status'] = 'A_B_IDENTICAL' if all(first[k] == second[k]
        for k in ['pixel_sha256', 'result', 'exit_code']) else 'A_B_DIFFERENT'
    result['pairs'].append(pair)
    save()
    print(case, pair['status'], 'CPU=' + first['cpu_quality_status'], flush=True)
    assert pair['status'] == 'A_B_IDENTICAL', pair

for fmt in ['bc4', 'bc7']:
    for api in ['legacy', 'core', 'khr']:
        for label in ['parent', 'candidate']:
            name = label + '-' + fmt + '-state-' + api
            record, text = run(name, 'vk-bcn-pattern-probe',
                [remote + '/' + label + '.so', remote, fmt, 'state', api])
            assert record['exit_code'] == 0 and 'bcn_state=PASS ' in text, text[-3000:]
            assert 'wrong=0 guard_violations=0' in text
            record.update(status='PASS', result_lines=[s for s in text.splitlines()
                                                       if s.startswith('bcn_state=')])
            result['controls'].append(record)
            save()
            print(name, 'PASS', flush=True)
for mode in ['zero', 'cross-queue', 'chains']:
    for label in ['parent', 'candidate']:
        argv = [remote + '/' + label + '.so', remote + '/stall.comp.spv', '200']
        if mode != 'cross-queue':
            argv.append(mode)
        record, text = run(label + '-sync-' + mode, 'vk-stall-probe', argv)
        marker = 'chain_probe=PASS cases=6 wrong=0' if mode == 'chains' else 'stall_probe=PASS '
        assert record['exit_code'] == 0 and marker in text, text[-4000:]
        assert not re.search(r'=FAIL\b|wrong=[1-9]', text), text[-4000:]
        record.update(status='PASS', result_lines=[s for s in text.splitlines()
            if s.startswith(('chain_probe=', 'stall_probe=', 'CHAIN ', 'RESULT ', 'TIMING '))])
        result['controls'].append(record)
        save()
        print(label, mode, 'PASS', flush=True)
result['final'] = state()
assert result['final']['faults'] == initial['faults']
result['status'] = 'PASS'
save()
print('expanded_device=PASS pairs=' + str(len(result['pairs'])) +
      ' controls=' + str(len(result['controls'])) + ' games_tested=0', flush=True)
