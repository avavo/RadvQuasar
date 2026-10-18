"""Measure paired native Vulkan workloads in an existing debuggable Android lab."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
import re
import shlex
import statistics
import subprocess
import time

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--adb', required=True)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--app', default='com.winlator.vanilla')
p.add_argument('--lab', default='files/quasar-lab/independent-release-20261015')
p.add_argument('--driver', action='append', required=True, help='label=local library')
p.add_argument('--trials', type=int, default=5, choices=range(3, 10))
p.add_argument('--workload', action='append', choices=['bc4', 'bc5', 'bc7', 'hdr', 'oit', 'subpasses', 'nbody'])
p.add_argument('--driver-env', action='append', default=[], help='label:QUASAR_OPTION=value for a diagnostic cohort')
p.add_argument('--probe', action='append', default=[], help='workload=lab executable for an instrumented diagnostic cohort')
a = p.parse_args()
if not re.fullmatch(r'[\w.]+', a.app) or not re.fullmatch(r'files/[\w/.-]+', a.lab) or '..' in a.lab:
    p.error('Invalid app/lab')
a.output.mkdir(parents=True, exist_ok=False)
sha = lambda data: hashlib.sha256(data).hexdigest()
runner_sha256 = sha(Path(__file__).read_bytes())
drivers = {}
for item in a.driver:
    label, source = item.split('=', 1)
    if not re.fullmatch(r'[\w-]+', label) or label in drivers: p.error('Invalid/duplicate driver label')
    source = Path(source)
    drivers[label] = {'path': source, 'sha256': sha(source.read_bytes())}
driver_options = {label: {} for label in drivers}
for item in a.driver_env:
    label, option = item.split(':', 1)
    key, value = option.split('=', 1)
    if label not in drivers or not re.fullmatch(r'(QUASAR_|RADV_)[A-Z0-9_]+', key) or not re.fullmatch(r'[\w.,-]+', value):
        p.error('Invalid driver environment override')
    driver_options[label][key] = value

def call(*args):
    return subprocess.check_output([a.adb, *args], timeout=45).decode().strip()

def active():
    r = subprocess.run([a.adb, 'shell', 'pidof', 'com.faux.vktest:run'], capture_output=True, timeout=10)
    if r.returncode not in [0, 1]: raise RuntimeError('Cannot check concurrent benchmark')
    return bool(r.stdout.strip())

def battery():
    text = call('shell', 'dumpsys', 'battery')
    match = re.search(r'^\s*temperature:\s*(\d+)', text, re.M)
    if not match: raise RuntimeError('Battery temperature unavailable')
    return int(match[1]) / 10

base = '/data/user/0/' + a.app + '/' + a.lab
for label, driver in drivers.items():
    temp = '/data/local/tmp/quasar-performance-' + label + '.so'
    subprocess.run([a.adb, 'push', str(driver['path']), temp], check=True, capture_output=True)
    call('shell', 'run-as', a.app, 'cp', temp, a.lab + '/' + label + '.so')
    if call('shell', 'run-as', a.app, 'sha256sum', a.lab + '/' + label + '.so').split()[0] != driver['sha256']:
        raise RuntimeError('Transfer identity differs')

tasks = [('bc4', 'bcn-probe', {'QUASAR_BCN_FORMAT': 'bc4', 'QUASAR_BCN_SCENE': 'bench'}),
         ('bc5', 'bcn-probe', {'QUASAR_BCN_FORMAT': 'bc5', 'QUASAR_BCN_SCENE': 'bench'}),
         ('bc7', 'bcn-probe', {'QUASAR_BCN_FORMAT': 'bc7', 'QUASAR_BCN_SCENE': 'bench'}),
         ('hdr', 'hdr-bench', {}), ('oit', 'oit-bench', {}),
         ('subpasses', 'render-clear-bench', {}),
         ('nbody', 'nbody-bench', {'QUASAR_NBODY_BATCH': '8', 'QUASAR_NBODY_SHARED': '1024', 'QUASAR_NBODY_ONLY_HEAVY': '1'})]
if a.workload:
    tasks = [task for task in tasks if task[0] in a.workload]
probe_overrides = {}
for item in a.probe:
    workload, probe = item.split('=', 1)
    if workload not in ['hdr', 'oit', 'subpasses', 'nbody'] or not re.fullmatch(r'[\w-]+', probe):
        p.error('Invalid workload/probe override')
    probe_overrides[workload] = probe
tasks = [(name, probe_overrides.get(name, probe), options) for name, probe, options in tasks]
common = {'LD_LIBRARY_PATH': '/data/user/0/' + a.app + '/files/imagefs/usr/lib:/system/lib64',
          'LD_PRELOAD': '/system/lib64/libcrypto.so', 'RADV_XCLIPSE_ADPF': '0',
          'QUASAR_LOG': '0', 'QUASAR_DIAG': '0', 'MESA_SHADER_CACHE_DISABLE': 'true'}
dimensions = ['width', 'height', 'format', 'layers', 'sort', 'divergent', 'passes', 'draws', 'linear', 'count', 'group', 'shared', 'batch']
records, cases = [], collections.defaultdict(lambda: collections.defaultdict(list))
labels = list(drivers)
for trial in range(a.trials):
    order = labels[trial % len(labels):] + labels[:trial % len(labels)]
    for name, probe, options in tasks:
        for label in order:
            heat = battery()
            if active(): raise RuntimeError('Concurrent Faux benchmark; no GPU commands submitted')
            faults = call('shell', 'cat', '/sys/kernel/gpu/gpu_info')
            clock_before = call('shell', 'cat', '/sys/kernel/gpu/gpu_clock')
            env = common | options | driver_options[label]
            command = [base + '/' + probe, base + '/' + label + '.so', base]
            if probe == 'bcn-probe':
                command = [base + '/' + probe, base + '/' + label + '.so', base + '/bcn', options['QUASAR_BCN_FORMAT'], 'bench', 'core']
            script = 'cd ' + shlex.quote(base) + '\n' + shlex.join(['env', *[k + '=' + v for k, v in env.items()], 'timeout', '-s', 'KILL', '60', *command]) + '\n'
            started = time.time()
            run = subprocess.run([a.adb, 'shell', '-T', 'run-as', a.app, 'sh'], input=script.encode(), capture_output=True, timeout=90)
            log = run.stdout + run.stderr
            stem = f'{name}-{trial+1}-{label}'
            (a.output / (stem + '.log')).write_bytes(log)
            concurrent = active()
            after = call('shell', 'cat', '/sys/kernel/gpu/gpu_info')
            record = {'name': stem, 'driver': label, 'driver_sha256': drivers[label]['sha256'], 'probe': probe,
                      'probe_sha256': call('shell', 'run-as', a.app, 'sha256sum', a.lab + '/' + probe).split()[0],
                      'trial': trial + 1, 'started_unix': started, 'exit': run.returncode,
                      'fault_counters_stable': faults == after, 'concurrent_faux': concurrent,
                      'clock_before': clock_before, 'clock_after': call('shell', 'cat', '/sys/kernel/gpu/gpu_clock'),
                      'battery_before_c': heat, 'battery_pause_c': None, 'environment': env,
                      'order': order, 'log_sha256': sha(log), 'results': [], 'gpu_samples': []}
            for line in log.decode(errors='replace').splitlines():
                if re.match(r'^(hdr_sample|oit_sample|render_sample|nbody_sample) ', line):
                    fields = dict(re.findall(r'(\w+)=(\S+)', line))
                    record['gpu_samples'].append(fields)
                if not re.match(r'^(bcn_bench|hdr_bench|oit_bench|render_bench|nbody_bench)=PASS ', line): continue
                fields = dict(re.findall(r'(\w+)=(\S+)', line))
                metric = next((k for k in ['gpu_ms_per_operation', 'gpu_median_ms', 'gpu_ms'] if k in fields), None)
                if not metric: continue
                if int(fields.get('wrong', 0)) or int(fields.get('guards', 0)) or int(fields.get('guard_violations', 0)):
                    raise RuntimeError('Incorrect rendering: ' + stem)
                identity = json.dumps({'workload': name} | {k: fields[k] for k in dimensions if k in fields}, sort_keys=True)
                cases[identity][label].append(float(fields[metric]))
                record['results'].append({'identity': json.loads(identity), 'gpu_ms': float(fields[metric]), 'raw': line})
            (a.output / (stem + '.json')).write_text(json.dumps(record, indent=2) + '\n')
            if run.returncode or faults != after or concurrent or not record['results']:
                raise RuntimeError('Failed/invalid performance measurement: ' + stem)
            records.append(record)
            print(stem, 'PASS', [(r['identity'], r['gpu_ms']) for r in record['results']], flush=True)

summary = []
for identity, values in sorted(cases.items()):
    if set(values) != set(labels) or any(len(v) != a.trials for v in values.values()):
        raise RuntimeError('Incomplete workload pairs')
    summary.append({'identity': json.loads(identity), 'drivers': {k: {'samples_ms': v, 'median_ms': statistics.median(v)} for k, v in values.items()}})
public_records = []
for record in records:
    path = a.output / (record['name'] + '.json')
    public_records.append(record | {'source_record_sha256': sha(path.read_bytes())})
(a.output / 'summary.json').write_text(json.dumps({'status': 'PASS', 'trials': a.trials, 'driver_sha256': {k: v['sha256'] for k, v in drivers.items()},
    'source_runner_sha256': runner_sha256, 'driver_order_policy': 'rotate first driver every trial',
    'dvfs_controlled': False, 'clocks_forced': False, 'games_tested': False, 'cpu_compile_performance_measured': False,
    'summary': summary, 'records': public_records}, indent=2) + '\n')
print('PAIRED_PERFORMANCE_COMPLETE', len(records), len(summary), flush=True)
