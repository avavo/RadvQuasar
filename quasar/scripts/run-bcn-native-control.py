import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess

p = argparse.ArgumentParser()
p.add_argument('--adb', required=True)
p.add_argument('--serial', required=True)
p.add_argument('--directory', required=True, type=Path)
a = p.parse_args()
adb = [a.adb, '-s', a.serial]
remote = '/data/local/tmp/quasar-bcn-options-20261017'
a.directory.mkdir(parents=True, exist_ok=False)

def shell(command):
    return subprocess.check_output([*adb, 'shell', command], timeout=25).decode(errors='replace')

def state():
    processes = shell('ps -A -o NAME').splitlines()
    if any('eden_emulator' in name or 'vk-bcn-pattern' in name or name.startswith(('com.winlator', 'com.faux.vktest')) for name in processes):
        raise RuntimeError('Another graphics workload is active')
    gpu = float(shell('cat /sys/kernel/gpu/gpu_tmu').split()[0])
    battery = int(re.search(r'^\s*temperature:\s*(\d+)', shell('dumpsys battery'), re.M)[1]) / 10
    faults = {k: int(v) for k, v in re.findall(r'"(GHG_S|GTO_S|GPF_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"', shell('cat /sys/kernel/gpu/gpu_info'))}
    if len(faults) != 6:
        raise RuntimeError('GPU counters unavailable')
    return {'gpu_c': gpu, 'battery_c': battery, 'faults': faults}

before = state()
result = {'initial': before, 'formats': {}, 'games_tested': False,
    'runner_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest()}
for label in ['stock-native', 'quasar-native']:
    shell('mkdir -p ' + remote + '/' + label)
for fmt in ['bc1s', 'bc1rgbs', 'bc2s', 'bc3s']:
    row = result['formats'][fmt] = {}
    for label, driver in [('stock-native', 'system'), ('quasar-native', remote + '/candidate.so')]:
        current = state()
        env = {'MESA_SHADER_CACHE_DISABLE': 'true', 'QUASAR_BCN_COMPRESSED': '0',
            'QUASAR_LOG': '0', 'QUASAR_DIAG': '0', 'TMPDIR': remote + '/' + label}
        if label == 'quasar-native':
            env['BCN_REFERENCE_DIR'] = remote + '/stock-native'
        command = ['timeout', '-s', 'KILL', '25', 'env', *[k + '=' + v for k, v in env.items()],
            remote + '/vk-bcn-pattern-probe', driver, remote, fmt, 'tight', 'core']
        run = subprocess.run([*adb, 'shell', shlex.join(command)], capture_output=True, timeout=35)
        log = run.stdout + run.stderr
        (a.directory / (label + '-' + fmt + '.log')).write_bytes(log)
        after = state()
        if run.returncode not in [0, 1] or before['faults'] != current['faults'] or current['faults'] != after['faults']:
            raise RuntimeError('Device fault or missing run')
        output = subprocess.check_output([*adb, 'exec-out', 'cat', remote + '/' + label + '/' + fmt + '-tight.rgba'], timeout=15)
        (a.directory / (label + '-' + fmt + '.rgba')).write_bytes(output)
        lines = [line for line in log.decode(errors='replace').splitlines() if line.startswith('bcn_pattern=')]
        if not lines or (label == 'quasar-native' and 'bcn_pattern=PASS' not in lines[-1]):
            raise RuntimeError('Native output differs from stock')
        row[label] = {'exit': run.returncode, 'pixel_sha256': hashlib.sha256(output).hexdigest(),
            'pixel_bytes': len(output), 'results': lines, 'before': current, 'after': after}
    row['byte_identical'] = row['stock-native']['pixel_sha256'] == row['quasar-native']['pixel_sha256']
    print(fmt, 'byte_identical=' + str(row['byte_identical']), flush=True)
result['final'] = state()
result['status'] = 'PASS' if all(row['byte_identical'] for row in result['formats'].values()) else 'FAIL'
(a.directory / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
