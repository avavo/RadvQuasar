"""Publish reviewed, path-free derivatives of the dated driver regression lab."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import statistics

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--comparison', required=True, type=Path)
p.add_argument('--release', required=True, type=Path)
p.add_argument('--output', required=True, type=Path)
a = p.parse_args()
a.output.mkdir(parents=True, exist_ok=True)
sha = lambda b: hashlib.sha256(b).hexdigest()
read = lambda p: json.loads(p.read_bytes())


def write(name, data):
    (a.output / name).write_text(json.dumps(data, indent=2, ensure_ascii=False) + '\n', encoding='utf-8', newline='\n')


def compact(path):
    raw = read(path)
    label = raw.get('label', path.stem)
    log = path.with_suffix('.log')
    stable = raw['gpu_before'] == raw['gpu_after']
    if not stable or raw.get('concurrent_faux_before') or raw.get('concurrent_faux_after'):
        raise RuntimeError('Fault/concurrent record: ' + label)
    row = {'name': label, 'driver_sha256': raw['driver_sha256'], 'probe': raw['probe'],
           'probe_sha256': raw['probe_sha256'], 'exit': raw['exit'], 'fault_counters_stable': stable,
           'source_record_sha256': sha(path.read_bytes()), 'source_log_sha256': sha(log.read_bytes())}
    row['battery_pause_overridden_by_user'] = bool(raw.get('thermal_override_requested_by_user') or
        raw.get('thermal_pause_overridden_by_user_for_remaining_comparison'))
    for source, target in [('status', 'status'), ('family', 'family'),
                           ('battery_before_c', 'battery_before_c'),
                           ('battery_temperature_before', 'battery_before_c'),
                           ('gpu_clock_before', 'clock_before'), ('gpu_clock_after', 'clock_after')]:
        if source in raw:
            row[target] = raw[source]
    lines = log.read_bytes().decode(errors='replace').splitlines()
    row['results'] = [line for line in lines if re.match(
        r'^(bcn_pattern=|bcn_queries=|bcn_bench=|hdr_bench=|oit_bench=|render_bench=|nbody_bench=)', line)]
    return row


baseline = read(a.comparison / 'baseline.json')
write('baseline.json', baseline)
write('language-comparison.json', read(a.comparison / 'language-comparison.json'))
write('old-material-controls.json', read(a.comparison / 'old-materials/summary.json'))

observations = read(a.comparison / 'bcn-complete-summary.json')['records']
matrix = []
for item in observations:
    row = compact(a.comparison / (item['label'] + '.json'))
    row['classification'] = 'PASS' if row['exit'] == 0 else (
        'UNSUPPORTED_FEATURE' if row['exit'] == 3 else 'ORACLE_UNAVAILABLE' if row['exit'] == 2
        else 'UNRESOLVED_ORACLE_DIFFERENCE')
    matrix.append(row)
write('v031-v041-bcn-matrix.json', {'records': matrix, 'cases': len(matrix),
    'classification_counts': dict(Counter(r['classification'] for r in matrix)),
    'thresholds_relaxed': False, 'game_tested': False,
    'notes': 'Native BC1–BC3 sRGB deltas and anisotropy/view-alias oracle differences occur on both drivers; unresolved cases are not passes.'})

canonical = {}
for directory in ['broad', 'broad-retry2']:
    for raw in read(a.comparison / directory / 'summary.json')['records']:
        canonical[raw['label']] = compact(a.comparison / directory / (raw['label'] + '.json'))
for row in canonical.values():
    if row['family'] == 'task':
        row.update(classification='UNSUPPORTED_FEATURE', reason='taskShader=0; creation failure is not an executed task-shader test')
    else:
        row['classification'] = row['status']
scenes = read(a.comparison / 'scene-comparisons.json')
write('v031-v041-native.json', {'records': list(canonical.values()), 'cases': len(canonical),
    'classifications': dict(Counter(r['classification'] for r in canonical.values())),
    'scene_pairs': scenes, 'scene_pairs_with_readbacks': sum(r['buffers'] > 0 for r in scenes),
    'scene_pairs_skipped': sum(r['old_status'] == 'SKIP' for r in scenes),
    'd24_comparison': 'Mask the undefined fourth byte; compare the three defined depth bytes',
    'physical_scanout_tested': False, 'ray_tracing_execution_tested': False,
    'notes': 'RGB/PVRTC fail only on v0.4.1 and are repaired in the successor. Legacy PVRTC fixture absence is a laboratory limitation. EXECUTED is not an independent absolute pixel pass.'})

perf = [compact(path) for path in sorted(a.comparison.glob('perf-*.json'))]
if len(perf) != 42 or any(r['exit'] for r in perf):
    raise RuntimeError('Incomplete original performance comparison')
summary = []
for family in ['bc4', 'bc5', 'bc7', 'hdr', 'oit', 'subpasses', 'nbody']:
    values = {}
    for side in ['old', 'new']:
        samples = []
        for row in perf:
            if not row['name'].startswith('perf-' + family + '-') or not row['name'].endswith('-' + side):
                continue
            candidates = row['results']
            if family in ['bc4', 'bc5', 'bc7']: candidates = [line for line in candidates if line.startswith('bcn_bench=')]
            if family == 'hdr': candidates = [line for line in candidates if 'width=3840 height=2160' in line]
            if family == 'oit': candidates = [line for line in candidates if 'width=512 height=512 layers=16' in line]
            if family == 'subpasses': candidates = [line for line in candidates if 'width=3840 height=2160' in line and 'linear=0' in line]
            if len(candidates) != 1:
                raise RuntimeError('Ambiguous performance sample: ' + row['name'])
            samples.append(float(re.search(r'gpu_(?:median_)?ms(?:_per_operation)?=([0-9.]+)', candidates[0])[1]))
        if len(samples) != 3: raise RuntimeError('Missing pair: ' + family)
        values[side] = {'runs_ms': samples, 'median_ms': statistics.median(samples)}
    summary.append({'family': family, **values,
                    'median_time_reduction_percent': 100 * (1 - values['new']['median_ms'] / values['old']['median_ms'])})
write('v031-v041-performance.json', {'records': perf, 'summary': summary, 'dvfs_controlled': False,
    'clocks_forced': False, 'game_fps_established': False,
    'notes': 'Three pairs with second order reversed. Large clock variation prevents a general performance claim; positive reduction means less time.'})

seed = a.comparison / 'seeded-final'
manifest = read(seed / 'manifest.json')
source = read(seed / 'summary.json')
driver = sha((a.release / 'own-bptc.so').read_bytes())
candidate = next(d for d in manifest['drivers'] if d['label'] == 'candidate')
if candidate['sha256'] != driver or source['failures'] or source['cases'] != 2 * manifest['cases_per_driver']:
    raise RuntimeError('Seeded regression incomplete or bound to another driver')
seed_rows = []
for raw in source['records']:
    label = raw['case'] + '-' + raw['driver_label']
    record, log = seed / (label + '.json'), seed / (label + '.log')
    if raw != read(record) or raw['raw_log_sha256'] != sha(log.read_bytes()):
        raise RuntimeError('Seeded evidence changed: ' + label)
    if raw['status'] != 'PASS' or raw['gpu_before'] != raw['gpu_after'] or raw['concurrent_faux_after']:
        raise RuntimeError('Invalid seeded case: ' + label)
    if 'wrong=0 ' not in raw['oracle_result'] or 'guard_violations=0 ' not in raw['oracle_result']:
        raise RuntimeError('Missing strict oracle success: ' + label)
    row = {k: v for k, v in raw.items() if k not in ['gpu_before', 'gpu_after', 'time_started_batch_unix']}
    row.update(name=label, source_record_sha256=sha(record.read_bytes()), source_log_sha256=sha(log.read_bytes()), fault_counters_stable=True)
    seed_rows.append(row)
write('seeded-regression.json', {'status': 'PASS', 'candidate_driver_sha256': driver,
    'cases': source['cases'], 'cases_per_driver': manifest['cases_per_driver'],
    'manifest': manifest, 'records': seed_rows, 'source_manifest_sha256': sha((seed / 'manifest.json').read_bytes()),
    'source_summary_sha256': sha((seed / 'summary.json').read_bytes()),
    'game_tested': False, 'compressed_carrier_mode': 0, 'thresholds_relaxed': False})

broad = a.comparison / 'broad-final'
rows = [compact(broad / (raw['label'] + '.json')) for raw in read(broad / 'summary.json')['records']]
if any(r['driver_sha256'] != driver or r['status'] == 'FAIL' for r in rows):
    raise RuntimeError('Unexpected final native failure')
final_scenes = []
for row in rows:
    if not row['name'].startswith('scene-') or row['status'] != 'EXECUTED':
        continue
    family = row['family']
    older = a.comparison / 'broad' / (family + '-old')
    current = broad / row['name']
    files = []
    for old_file in sorted(older.glob('*')):
        if old_file.suffix not in ['.bin', '.rgba']:
            continue
        current_file = current / old_file.name
        x, y = bytearray(old_file.read_bytes()), bytearray(current_file.read_bytes())
        mask = '__D24__' in old_file.name
        if mask:
            x[3::4] = bytes(len(x[3::4])); y[3::4] = bytes(len(y[3::4]))
        if x != y:
            raise RuntimeError('Final scene differs from v0.3.1: ' + family + '/' + old_file.name)
        files.append({'name': old_file.name, 'bytes': len(x), 'old_sha256': sha(old_file.read_bytes()),
                      'candidate_sha256': sha(current_file.read_bytes()), 'undefined_d24_byte_masked': mask})
    if not files:
        raise RuntimeError('No scene readback: ' + family)
    final_scenes.append({'scene': family, 'status': 'PAIRED_EQUAL', 'files': files})
write('broader-native-regression.json', {'candidate_driver_sha256': driver, 'records': rows,
    'classifications': dict(Counter(r['status'] for r in rows)), 'cases': len(rows),
    'paired_scenes': final_scenes,
    'game_tested': False, 'task_shader_execution_tested': False, 'ray_tracing_execution_tested': False,
    'notes': 'Unsupported task shaders and unavailable legacy video/PVRTC fixtures are excluded explicitly; four independent PVRTC fixture groups execute instead. Capability and RT-pipeline creation queries do not establish execution support.'})
audit_path = a.comparison / 'final-reference-audit.json'
audit = read(audit_path)
write('source-comparison-audit.json', {k: v for k, v in audit.items() if k != 'files'} | {
    'files': [{'file': r['file'], 'matched_lines': r['matched_lines']} for r in audit['files']],
    'source_record_sha256': sha(audit_path.read_bytes()),
    'scope_limit': 'Includes upstream Android sync-header materialization, shared ABI/hardware constants, and executable compatibility. Text matching is not exclusive authorship or a clean-room audit.'})
print(json.dumps({'seeded_cases': len(seed_rows), 'broader_cases': len(rows),
                  'old_scene_pairs_with_readbacks': sum(r['buffers'] > 0 for r in scenes),
                  'textual_context_matches': audit['total']}))
