"""Check identical ASTC streams and summarize loop-control tradeoffs."""
from pathlib import Path
import hashlib
import json
import statistics
import subprocess
import sys

root = Path(__file__).resolve().parents[2]
folder = root / 'artifacts/bcn-round3-20261017'
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
read = lambda name: json.loads((folder / name / 'results.json').read_bytes())
result = {'status': 'VALIDATED_PROTOTYPE_ONLY', 'games_tested': False,
          'dvfs_controlled': False, 'streams': [], 'memory_comparisons': []}
groups = [
    ('bc7-loop-extra-device01', 'bc7-extra-selected-device01', 'bc7-extra-selected-host01'),
    ('bc7-loop-deferred-device01', 'bc7-deferred-device01', 'bc7-extra-late64-host01'),
    ('bc7-loop-deferred-seed01', 'bc7-deferred-seed01', 'bc7-late64-seed-host01'),
]
for current_name, previous_name, model in groups:
    current, previous = read(current_name), read(previous_name)
    if not current['status'].startswith('COMPLETE') or not current['build_manifest']['keep_extra_loop']:
        raise RuntimeError('Unfinished or wrong build: ' + current_name)
    captures = []
    for run in current['runs']:
        if run['purpose'] != 'quality':
            continue
        before = next(r for r in previous['runs'] if r['name'] == run['name'])
        for key in ['source.bcn', 'astc']:
            left = folder / current_name / run['files'][key]['name']
            right = folder / previous_name / before['files'][key]['name']
            if sha(left) != run['files'][key]['sha256'] or left.read_bytes() != right.read_bytes():
                raise RuntimeError('Loop hint changed stream/input: ' + run['name'])
        captures.append(run['name'])
    quality_path = folder / current_name / 'quality-summary.json'
    if not quality_path.exists():
        subprocess.run([sys.executable, str(root / 'quasar/scripts/analyze-bcn-round2.py'),
                        '--astc', str(folder / current_name),
                        '--host-directory', str(folder / model)], check=True, cwd=root)
    quality = json.loads(quality_path.read_bytes())
    if sorted(captures) != sorted(r['name'] for r in quality['runs']):
        raise RuntimeError('Oracle capture coverage differs')
    if not all(r['model_byte_identical'] for r in quality['runs']):
        raise RuntimeError('CPU model differs')
    result['streams'].append({'dataset': current_name, 'previous': previous_name,
                              'captures': len(captures), 'byte_identical': True,
                              'quality_summary_sha256': sha(quality_path)})

for current_name, previous_name in [
    ('bc7-4k-loop-extra01', 'bc7-4k-extra-bounded01'),
    ('bc7-4k-loop-deferred01', 'bc7-4k-deferred01')]:
    pair = []
    for name in [previous_name, current_name]:
        data = read(name)
        if not data['status'].startswith('COMPLETE') or len(data['runs']) != 3:
            raise RuntimeError('Missing three-process 4K cohort: ' + name)
        peaks, times = [], []
        for run in data['runs']:
            if run['exit'] or run['before']['faults'] != run['after']['faults']:
                raise RuntimeError('Device failure: ' + name)
            for record in run['results']:
                if record['record'] == 'storage_measured_memory':
                    peaks.append(int(record['sampled_gpu_peak_bytes']) / 1048576)
                if record['record'] == 'storage_conversion' and record['phase'] == 'warm':
                    times.append(float(record['gpu_ms_per_upload']))
        pair.append({'dataset': name, 'gpu_peak_mib': peaks,
                     'gpu_ms': times, 'median_gpu_ms': statistics.median(times)})
    result['memory_comparisons'].append({'before': pair[0], 'after': pair[1],
        'median_peak_saved_mib': statistics.median(pair[0]['gpu_peak_mib']) - statistics.median(pair[1]['gpu_peak_mib']),
        'is_total_game_ram': False, 'is_paired_performance_comparison': False})
(folder / 'loop-validation.json').write_text(json.dumps(result, indent=2) + '\n')
print('LOOP_CONTROL_VALIDATED', sum(r['captures'] for r in result['streams']))
