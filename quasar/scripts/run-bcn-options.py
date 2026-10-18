import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import statistics
import subprocess
import time

p = argparse.ArgumentParser()
p.add_argument('--adb', required=True)
p.add_argument('--serial', required=True)
p.add_argument('--driver', required=True, type=Path)
p.add_argument('--probe-directory', required=True, type=Path)
p.add_argument('--output', required=True, type=Path)
p.add_argument('--resume', action='store_true')
a = p.parse_args()
a.output.mkdir(parents=True, exist_ok=a.resume)
adb = [a.adb, '-s', a.serial]
remote = '/data/local/tmp/quasar-bcn-options-20261017'
sha = lambda data: hashlib.sha256(data).hexdigest()

def shell(script, timeout=25):
    return subprocess.check_output([*adb, 'shell', script], timeout=timeout).decode(errors='replace')

def snapshot():
    processes = shell('ps -A -o NAME').splitlines()
    active = [name for name in processes if 'eden_emulator' in name or name.startswith(('com.winlator', 'com.faux.vktest'))
        or 'vk-bcn-pattern' in name or 'vk-bcn-alloc' in name]
    if active:
        raise RuntimeError('Another graphics workload is active: ' + ', '.join(active))
    battery = re.search(r'^\s*temperature:\s*(\d+)', shell('dumpsys battery'), re.M)
    gpu = float(shell('cat /sys/kernel/gpu/gpu_tmu').strip().split()[0])
    if not battery:
        raise RuntimeError('Battery temperature unavailable')
    counters = {k: int(v) for k, v in re.findall(r'"(GHG_S|GTO_S|GPF_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"', shell('cat /sys/kernel/gpu/gpu_info'))}
    if len(counters) != 6:
        raise RuntimeError('GPU fault counters unavailable')
    return {'battery_c': int(battery[1]) / 10, 'gpu_c': gpu, 'faults': counters,
            'gpu_clock': shell('cat /sys/kernel/gpu/gpu_clock').strip()}

def cool():
    return snapshot()

cohorts = {
    'default': {},
    'bc4-bc3': {'QUASAR_BCN_COMPRESSED': '1'},
    'compressed': {'QUASAR_BCN_COMPRESSED': '2'},
    'compressed-exact': {'QUASAR_BCN_COMPRESSED': '2', 'RADV_XCLIPSE_BCSNORM_EXACT': '1', 'RADV_XCLIPSE_BC7SRGB_RGBA8': '1'},
    'compressed-alias-requested': {'QUASAR_BCN_COMPRESSED': '2', 'RADV_XCLIPSE_BC5_ALIAS': '1', 'RADV_XCLIPSE_BC7_ALIAS': '1'},
}
common = {'MESA_SHADER_CACHE_DISABLE': 'true', 'RADV_XCLIPSE_ADPF': '0', 'QUASAR_LOG': '0', 'QUASAR_DIAG': '0',
    'QUASAR_BCN_COMPRESSED': '0', 'RADV_XCLIPSE_BCSNORM_EXACT': '0', 'RADV_XCLIPSE_BC7SRGB_RGBA8': '0',
    'RADV_XCLIPSE_BC5_ALIAS': '0', 'RADV_XCLIPSE_BC7_ALIAS': '0', 'RADV_XCLIPSE_NATIVE_ASTC': '1'}
result = {'driver_sha256': sha(a.driver.read_bytes()), 'runner_sha256': sha(Path(__file__).read_bytes()),
    'games_tested': False, 'clocks_forced': False, 'dvfs_controlled': False,
    'allocation_metric': 'vkGetImageMemoryRequirements, not resident process RAM',
    'alias_activation_independently_proven': False, 'cohorts': cohorts, 'runs': [], 'status': 'RUNNING'}
if a.resume:
    previous = json.loads((a.output / 'results.json').read_text(encoding='utf-8'))
    if previous['driver_sha256'] != result['driver_sha256'] or previous['cohorts'] != cohorts:
        raise RuntimeError('Resume inputs differ')
    result = previous
    result.setdefault('resumes', []).append({'time_unix': time.time(), 'previous_error': result.pop('error', None),
        'runner_sha256': sha(Path(__file__).read_bytes())})
    result['status'] = 'RUNNING'
completed = {record['name'] for record in result['runs']}
result.setdefault('thermal_policy_changes', []).append({'time_unix': time.time(), 'battery_pause_c': 45,
    'gpu_pause_c': None, 'reason': 'User requested battery-only pause at 45 C'})

def save():
    (a.output / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')

def run(cohort, kind, fmt=None, variant=None, trial=None):
    name = '-'.join(str(item) for item in [cohort, kind, fmt, variant, trial] if item is not None)
    if name in completed:
        return
    before = cool()
    command = [remote + '/vk-bcn-allocation-probe', remote + '/candidate.so'] if kind == 'allocation' else [
        remote + '/vk-bcn-pattern-probe', remote + '/candidate.so', remote, fmt, variant, 'core']
    environment = common | cohorts[cohort]
    started = time.time()
    execution = subprocess.run([*adb, 'shell', shlex.join(['timeout', '-s', 'KILL', '25', 'env',
        *[k + '=' + v for k, v in environment.items()], *command])], capture_output=True, timeout=35)
    log = execution.stdout + execution.stderr
    log_path = a.output / (name + '.log')
    if log_path.exists():
        (a.output / (name + '.interrupted.log')).write_bytes(log_path.read_bytes())
    log_path.write_bytes(log)
    after = snapshot()
    lines = [line for line in log.decode(errors='replace').splitlines()
        if line.startswith(('bcn_allocation=', 'bcn_pattern=', 'bcn_bench=', 'bcn_cold_upload ', 'bcn_queries='))]
    parsed = [dict(re.findall(r'(\w+)=(\S+)', line)) for line in lines]
    record = {'name': name, 'cohort': cohort, 'kind': kind, 'format': fmt, 'variant': variant, 'trial': trial,
        'started_unix': started, 'exit': execution.returncode, 'before': before, 'after': after,
        'environment': environment, 'log_sha256': sha(log), 'results': parsed, 'raw_results': lines}
    result['runs'].append(record)
    save()
    primary = [fields for fields in parsed if any(key in fields for key in ['bcn_pattern', 'bcn_bench', 'bcn_allocation'])]
    if before['faults'] != after['faults'] or execution.returncode not in [0, 1, 3] or not primary:
        raise RuntimeError('GPU fault, timeout, or missing result: ' + name)
    if any(int(fields.get('guard_violations', '0')) for fields in primary):
        raise RuntimeError('Readback guard violation: ' + name)
    print(name, 'exit=' + str(execution.returncode), 'gpu_c=' + str(after['gpu_c']),
        [(fields.get('bcn_pattern', fields.get('bcn_bench', fields.get('bcn_allocation'))),
          fields.get('max_delta'), fields.get('gpu_ms_per_operation')) for fields in primary][:3], flush=True)

try:
    initial = cool()
    if a.resume and initial['faults'] != result['initial']['faults']:
        raise RuntimeError('GPU fault counters changed while ADB was disconnected')
    result.setdefault('initial', initial)
    shell('mkdir -p ' + remote)
    files = [(a.driver, 'candidate.so')]
    files += [(path, path.name) for path in a.probe_directory.iterdir() if path.name in [
        'vk-bcn-pattern-probe', 'vk-bcn-allocation-probe'] or path.suffix == '.spv']
    result['files'] = {}
    for path, name in files:
        destination = remote + '/' + name
        subprocess.run([*adb, 'push', str(path), destination], check=True, capture_output=True, timeout=30)
        digest = sha(path.read_bytes())
        if shell('sha256sum ' + shlex.quote(destination)).split()[0] != digest:
            raise RuntimeError('Transferred file differs: ' + name)
        result['files'][name] = digest
    shell('chmod 700 ' + remote + '/vk-bcn-pattern-probe ' + remote + '/vk-bcn-allocation-probe')
    for cohort in cohorts:
        run(cohort, 'allocation')
    formats = ['bc4', 'bc4sn', 'bc5', 'bc5sn', 'bc6u', 'bc6s', 'bc7', 'bc7s',
        'bc1', 'bc1s', 'bc1rgb', 'bc1rgbs', 'bc2', 'bc2s', 'bc3', 'bc3s']
    variants = ['tight', 'padded', 'mip', 'array', 'volume', 'swizzle', 'imagecopy', 'blockcopy']
    for cohort, selected, scenes in [
        ('default', formats, variants), ('bc4-bc3', ['bc4'], variants),
        ('compressed', ['bc4', 'bc4sn', 'bc5', 'bc5sn', 'bc7', 'bc7s'], variants),
        ('compressed-exact', ['bc4sn', 'bc5sn', 'bc7s'], ['tight', 'mip', 'volume']),
        ('compressed-alias-requested', ['bc4sn', 'bc5', 'bc5sn', 'bc7', 'bc7s'], ['tight', 'mip', 'volume'])]:
        for fmt in selected:
            for variant in scenes:
                run(cohort, 'accuracy', fmt, variant)
    for cohort, selected in [('default', ['bc4sn', 'bc5sn', 'bc6u', 'bc6s']),
        ('compressed', ['bc4sn', 'bc5sn'])]:
        for fmt in selected:
            run(cohort, 'accuracy', fmt, 'float')
    pairs = [('default', 'bc4'), ('bc4-bc3', 'bc4'), ('compressed', 'bc4'),
        ('default', 'bc5'), ('compressed', 'bc5'), ('default', 'bc7'), ('compressed', 'bc7')]
    for trial in range(3):
        ordered = pairs if trial % 2 == 0 else list(reversed(pairs))
        for variant in ['bench', 'drawbench']:
            for cohort, fmt in ordered:
                run(cohort, 'performance', fmt, variant, trial + 1)
    summary = {}
    for record in result['runs']:
        if record['kind'] != 'performance':
            continue
        for fields in record['results']:
            if 'gpu_ms_per_operation' not in fields:
                continue
            key = '/'.join([record['cohort'], record['format'], record['variant']])
            group = summary.setdefault(key, {'samples_ms': [], 'wrong_pixels': [], 'accuracy_pass': True})
            group['samples_ms'].append(float(fields['gpu_ms_per_operation']))
            group['wrong_pixels'].append(int(fields['wrong']))
            group['accuracy_pass'] &= fields.get('bcn_bench') == 'PASS'
    for group in summary.values():
        group['median_ms'] = statistics.median(group['samples_ms'])
    result['performance'] = summary
    result['final'] = snapshot()
    result['status'] = 'COMPLETE_WITH_SEPARATE_ACCURACY_RESULTS'
    save()
    print('BCN_OPTIONS_COMPLETE', len(result['runs']), flush=True)
except Exception as error:
    result['status'] = 'STOPPED'
    result['error'] = str(error)
    save()
    raise
