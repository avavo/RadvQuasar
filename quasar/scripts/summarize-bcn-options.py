import argparse
import hashlib
import json
from pathlib import Path
import statistics

p = argparse.ArgumentParser()
p.add_argument('directory', type=Path)
a = p.parse_args()
source = a.directory / 'results.json'
result = json.loads(source.read_text(encoding='utf-8'))
summary = {'status': result['status'], 'driver_sha256': result['driver_sha256'],
    'source_results_sha256': hashlib.sha256(source.read_bytes()).hexdigest(),
    'games_tested': False, 'dvfs_controlled': False, 'allocation_is_resident_ram': False,
    'accuracy': {}, 'allocation': {}, 'performance': {},
    'fault_counters_stable': all(run['before']['faults'] == run['after']['faults'] == result['initial']['faults']
        for run in result['runs']), 'runs': len(result['runs'])}
for run in result['runs']:
    for fields in run['results']:
        if 'bcn_allocation' in fields:
            key = '/'.join([run['cohort'], fields['format'], fields['levels']])
            summary['allocation'][key] = {'bytes': int(fields['bytes']), 'mib': int(fields['bytes']) / 1048576,
                'alignment': int(fields['alignment'])}
        if 'bcn_pattern' in fields:
            key = '/'.join([run['cohort'], run['format']])
            group = summary['accuracy'].setdefault(key, {'cases': 0, 'pass': 0, 'fail': 0, 'skip': 0,
                'maximum_component_delta': 0, 'maximum_float_delta': 0, 'wrong_pixels': 0,
                'guard_violations': 0, 'failing_variants': []})
            group['cases'] += 1
            group[fields['bcn_pattern'].lower()] += 1
            group['maximum_component_delta'] = max(group['maximum_component_delta'], int(fields.get('max_delta', 0)))
            group['maximum_float_delta'] = max(group['maximum_float_delta'], float(fields.get('max_float_delta', 0)))
            group['wrong_pixels'] += int(fields.get('wrong', 0))
            group['guard_violations'] += int(fields.get('guard_violations', 0))
            if fields['bcn_pattern'] == 'FAIL':
                group['failing_variants'].append(run['variant'])
        if 'gpu_ms_per_operation' in fields:
            key = '/'.join([run['cohort'], run['format'], run['variant']])
            group = summary['performance'].setdefault(key, {'gpu_ms_samples': [], 'cold_total_ms_samples': [],
                'cold_record_ms_samples': [], 'wrong_pixels_samples': [], 'accuracy_pass': True})
            metric = 'gpu_ms' if fields['mode'] == 'draw' else 'gpu_ms_per_operation'
            group['metric'] = 'one full 512x512 draw split into 256 scissors' if fields['mode'] == 'draw' else 'one 512x512 upload, batch of 64'
            group['gpu_ms_samples'].append(float(fields[metric]))
            group['wrong_pixels_samples'].append(int(fields['wrong']))
            group['accuracy_pass'] &= fields['bcn_bench'] == 'PASS'
            for other in run['results']:
                if 'total_ms' in other and 'record_ms' in other:
                    group['cold_total_ms_samples'].append(float(other['total_ms']))
                    group['cold_record_ms_samples'].append(float(other['record_ms']))
for group in summary['performance'].values():
    for metric in ['gpu_ms', 'cold_total_ms', 'cold_record_ms']:
        group[metric + '_median'] = statistics.median(group[metric + '_samples'])
summary['temperature'] = {
    'battery_max_c': max(run['after']['battery_c'] for run in result['runs']),
    'gpu_max_c': max(run['after']['gpu_c'] for run in result['runs'])}
summary['alias_requested_allocation_changed'] = any(
    summary['allocation'][key]['bytes'] != summary['allocation'][key.replace('compressed-alias-requested/', 'compressed/')]['bytes']
    for key in summary['allocation'] if key.startswith('compressed-alias-requested/'))
(a.directory / 'summary.json').write_text(json.dumps(summary, indent=2) + '\n', encoding='utf-8')
print(json.dumps(summary, indent=2))
