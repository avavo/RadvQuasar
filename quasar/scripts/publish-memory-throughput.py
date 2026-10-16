"""Publish verified memory controls and paired workload timings without private paths."""
import argparse
import hashlib
import json
from pathlib import Path
import re

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--private', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
sha = lambda data: hashlib.sha256(data).hexdigest()
work = a.private
driver = sha((work / 'own-bptc.so').read_bytes())
baseline = sha((work / 'mesa-runtime.so').read_bytes())
a.output.mkdir(parents=True, exist_ok=True)

def write(name, data):
    text = json.dumps(data, indent=2) + '\n'
    if re.search(r'[A-Z]:[\\/]|/data/user/|/data/local/|RQCWC', text): raise RuntimeError('Private context: ' + name)
    (a.output / name).write_text(text)

memory = []
for side, label, digest in [('baseline', 'release-lifetime-old', baseline), ('candidate', 'release-lifetime-new', driver)]:
    path = work / (label + '.json')
    record = json.loads(path.read_bytes()); log = path.with_suffix('.log').read_bytes()
    if record['exit'] or record['driver_sha256'] != digest or record['gpu_before'] != record['gpu_after'] or record['concurrent_faux_before'] or record['concurrent_faux_after']:
        raise RuntimeError('Invalid memory control')
    text = log.decode(errors='replace')
    line = next(s for s in text.splitlines() if s.startswith('memory_lifetime_probe=PASS '))
    values = {k: int(v) for k, v in re.findall(r'(\w+)=(\d+)', line)}
    if values['cycles'] != 12 or values['textures'] != 48 or values['cycle_peak'] > values['cycle_first'] + (8 << 20):
        raise RuntimeError('Unbounded/incomplete memory control')
    memory.append({'side': side, 'driver_sha256': digest, 'probe_sha256': record['probe_sha256'],
                   'results': values, 'fault_counters_stable': True,
                   'source_record_sha256': sha(path.read_bytes()), 'source_log_sha256': sha(log)})
if memory[1]['results']['reset_freed_bytes'] <= memory[0]['results']['reset_freed_bytes']:
    raise RuntimeError('Release-resource control did not improve')
host_path = work / 'host-pool-release/validation.json'
host = json.loads(host_path.read_bytes())
if host['status'] != 'PASS': raise RuntimeError('Host memory checks failed')
for name, digest in host['inputs'].items():
    if sha(Path(name).read_bytes()) != digest: raise RuntimeError('Host input changed')
write('memory-pressure.json', {'status': 'PASS', 'candidate_driver_sha256': driver, 'baseline_driver_sha256': baseline,
    'controls': memory, 'host_result': host['result'], 'host_source_record_sha256': sha(host_path.read_bytes()),
    'host_input_sha256': {Path(name).resolve().relative_to(root).as_posix(): value for name, value in host['inputs'].items()},
    'gpu_faults_observed': False, 'device_8gb_tested': False, 're2_tested': False,
    'game_rss_pss_saving_measured': False, 'cma_cause_established': False,
    'command_bo_cache_population_observed': False,
    'interpretation': 'The release-reset control returns upload storage; bounded cycles pass on both drivers. This does not establish RE2 stability or a leak in the supplied report.',
    'probe_source_sha256': sha((root / 'quasar/tools/vk-memory-lifetime-probe.c').read_bytes())})

performance_dir = work / 'performance-final'
performance = json.loads((performance_dir / 'summary.json').read_bytes())
if performance['status'] != 'PASS' or performance['trials'] < 3 or performance['driver_sha256']['v044'] != driver or performance['driver_sha256']['v043'] != baseline:
    raise RuntimeError('Performance identity/trials differ')
if set(performance['driver_sha256']) != {'v031', 'v043', 'v044'} or len(performance['records']) != performance['trials'] * 21 or len(performance['summary']) != 19:
    raise RuntimeError('Incomplete release workload matrix')
for case in performance['summary']:
    if set(case['drivers']) != {'v031', 'v043', 'v044'} or any(len(row['samples_ms']) != performance['trials'] for row in case['drivers'].values()):
        raise RuntimeError('Incomplete release workload samples')
published = []
for row in performance['records']:
    path = performance_dir / (row['name'] + '.json'); log = path.with_suffix('.log')
    if sha(path.read_bytes()) != row['source_record_sha256'] or sha(log.read_bytes()) != row['log_sha256']:
        raise RuntimeError('Performance raw evidence differs')
    if row['exit'] or row['concurrent_faux'] or not row['fault_counters_stable']:
        raise RuntimeError('Invalid performance run')
    keep = {key: row[key] for key in ['name', 'driver', 'driver_sha256', 'probe', 'probe_sha256', 'trial', 'exit',
        'fault_counters_stable', 'concurrent_faux', 'clock_before', 'clock_after', 'battery_before_c', 'battery_pause_c',
        'log_sha256', 'results', 'source_record_sha256']}
    keep['configuration'] = {k: v for k, v in row['environment'].items() if k.startswith(('QUASAR_', 'RADV_', 'MESA_SHADER_'))}
    published.append(keep)
for row in performance['summary']:
    current = row['drivers']['v044']['median_ms']
    row['median_gpu_time_reduction_percent'] = {label: 100 * (1 - current / row['drivers'][label]['median_ms']) for label in ['v031', 'v043']}
write('paired-performance.json', {'status': 'PASS', 'candidate_driver_sha256': driver,
    'driver_sha256': performance['driver_sha256'], 'trials': performance['trials'], 'runs': len(published),
    'dvfs_controlled': False, 'clocks_forced': False, 'whole_game_fps_established': False,
    'source_runner_sha256': sha((root / 'quasar/scripts/run-driver-performance.py').read_bytes()),
    'summary': performance['summary'], 'records': published})
print('MEMORY_AND_PERFORMANCE_PUBLISHED', len(published))

repeat_path = work / 'performance-repeatability/summary.json'
if repeat_path.is_file():
    repeat = json.loads(repeat_path.read_bytes())
    expected = {'v043-a': baseline, 'v043-b': baseline, 'v044-a': driver, 'v044-b': driver}
    if repeat['status'] != 'PASS' or repeat['driver_sha256'] != expected or repeat['trials'] != 5 or len(repeat['records']) != 20 or len(repeat['summary']) != 4:
        raise RuntimeError('Invalid identical-binary repeatability cohort')
    rows = []
    for row in repeat['records']:
        path = repeat_path.parent / (row['name'] + '.json')
        if sha(path.read_bytes()) != row['source_record_sha256'] or sha(path.with_suffix('.log').read_bytes()) != row['log_sha256']:
            raise RuntimeError('Repeatability evidence changed')
        if row['exit'] or row['concurrent_faux'] or not row['fault_counters_stable'] or row['driver_sha256'] != expected[row['driver']]:
            raise RuntimeError('Invalid repeatability execution')
        rows.append({key: row[key] for key in ['name', 'driver', 'driver_sha256', 'probe_sha256', 'trial', 'exit',
            'fault_counters_stable', 'clock_before', 'clock_after', 'battery_before_c', 'battery_pause_c',
            'results', 'log_sha256', 'source_record_sha256']})
    for case in repeat['summary']:
        case['identical_binary_median_spread_percent'] = {}
        for version in ['v043', 'v044']:
            values = [case['drivers'][version + suffix]['median_ms'] for suffix in ['-a', '-b']]
            case['identical_binary_median_spread_percent'][version] = 100 * (max(values) / min(values) - 1)
    write('oit-repeatability.json', {'status': 'PASS', 'candidate_driver_sha256': driver, 'driver_sha256': expected,
        'trials': 5, 'runs': 20, 'dvfs_controlled': False, 'clocks_forced': False,
        'source_summary_sha256': sha(repeat_path.read_bytes()), 'summary': repeat['summary'], 'records': rows,
        'interpretation': 'Duplicate slots contain identical library bytes. Their medians vary; this does not erase the primary negative OIT observations or establish performance parity. The small unsorted case remains a performance concern.'})
    print('IDENTICAL_BINARY_REPEATABILITY_PUBLISHED', len(rows))
