"""Publish hash-checked platform successor results without private device paths."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--private', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--baseline-scenes', type=Path, required=True)
p.add_argument('--baseline-version', default='v0.4.2')
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
work, output = a.private, a.output
output.mkdir(parents=True, exist_ok=True)
sha = lambda data: hashlib.sha256(data).hexdigest()
read = lambda path: json.loads(path.read_bytes())

def write(name, data):
    text = json.dumps(data, indent=2, ensure_ascii=False) + '\n'
    if re.search(r'[A-Z]:[\\/]|/data/user/|/data/local/|RQCWC', text):
        raise RuntimeError('Private path/device identifier in derivative: ' + name)
    (output / name).write_text(text, encoding='utf-8', newline='\n')

driver = sha((work / 'own-bptc.so').read_bytes())
baseline = sha((work / 'mesa-runtime.so').read_bytes())
phases = read(work / 'phases.json')
if phases['driver_sha256'] != driver or not all(phases.get(name) for name in [
        'seeded', 'suite', 'wrapped_suite', 'native_suite', 'performance_suite', 'experiments', 'materials', 'broad', 'aliases']):
    raise RuntimeError('Incomplete device workflow')
manifest = read(work / 'seeded-final/manifest.json')
summary = read(work / 'seeded-final/summary.json')
if summary['failures'] or summary['cases'] != 2 * manifest['cases_per_driver']:
    raise RuntimeError('Seeded suite incomplete')
identities = {row['label']: row['sha256'] for row in manifest['drivers']}
if identities != {'baseline': baseline, 'candidate': driver}:
    raise RuntimeError('Seeded driver identity differs')
rows = []
for raw in summary['records']:
    name = raw['case'] + '-' + raw['driver_label']
    path = work / 'seeded-final' / (name + '.json')
    log = path.with_suffix('.log')
    if raw != read(path) or sha(log.read_bytes()) != raw['raw_log_sha256']:
        raise RuntimeError('Seeded evidence changed: ' + name)
    if raw['status'] != 'PASS' or raw['gpu_before'] != raw['gpu_after'] or raw['concurrent_faux_after']:
        raise RuntimeError('Invalid seeded execution')
    if 'wrong=0 ' not in raw['oracle_result'] or 'guard_violations=0 ' not in raw['oracle_result']:
        raise RuntimeError('Independent oracle/guard failure')
    row = {k: v for k, v in raw.items() if k not in ['gpu_before', 'gpu_after', 'time_started_batch_unix']}
    row.update(name=name, source_record_sha256=sha(path.read_bytes()), source_log_sha256=sha(log.read_bytes()), fault_counters_stable=True)
    rows.append(row)
write('seeded-regression.json', {'status': 'PASS', 'candidate_driver_sha256': driver, 'baseline_driver_sha256': baseline,
    'baseline_version': a.baseline_version, 'cases': len(rows), 'cases_per_driver': manifest['cases_per_driver'],
    'manifest': manifest, 'records': rows, 'game_tested': False, 'thresholds_relaxed': False,
    'source_manifest_sha256': sha((work / 'seeded-final/manifest.json').read_bytes()),
    'source_summary_sha256': sha((work / 'seeded-final/summary.json').read_bytes())})

broad = work / 'broad-final'
records, scene_pairs = [], []
for raw in read(broad / 'summary.json')['records']:
    path = broad / (raw['label'] + '.json')
    if read(path) != raw or raw['driver_sha256'] != driver or raw['gpu_before'] != raw['gpu_after'] or raw['status'] in ['FAIL', 'TEST_UNAVAILABLE']:
        raise RuntimeError('Invalid broader result: ' + raw['label'])
    row = {k: raw[k] for k in ['label', 'family', 'probe', 'probe_sha256', 'driver_sha256', 'exit', 'status', 'readbacks']}
    row.update(name=raw['label'], fault_counters_stable=True, source_record_sha256=sha(path.read_bytes()),
               source_log_sha256=sha(path.with_suffix('.log').read_bytes()))
    records.append(row)
    if raw['family'].startswith('scene-') and raw['status'] == 'EXECUTED':
        files = []
        for name in raw['readbacks']:
            current = broad / raw['label'] / name
            previous = a.baseline_scenes / raw['label'] / name
            left, right = previous.read_bytes(), current.read_bytes()
            if left != right:
                raise RuntimeError('Scene differs from ' + a.baseline_version + ': ' + raw['family'] + '/' + name)
            files.append({'name': name, 'bytes': len(right), 'baseline_sha256': sha(left), 'candidate_sha256': sha(right)})
        if not files: raise RuntimeError('Scene readback missing')
        scene_pairs.append({'scene': raw['family'], 'status': 'PAIRED_EQUAL', 'files': files})
write('broader-native-regression.json', {'candidate_driver_sha256': driver, 'baseline_driver_sha256': baseline,
    'baseline_version': a.baseline_version, 'cases': len(records), 'classifications': dict(Counter(row['status'] for row in records)),
    'records': records, 'paired_scenes': scene_pairs, 'game_tested': False, 'cts_tested': False,
    'physical_scanout_tested': False, 'ray_tracing_execution_tested': False})

alias = read(work / 'alias-controls/summary.json')
if alias['status'] != 'PASS' or alias['driver_sha256'] != driver or alias['pairs'] != 25:
    raise RuntimeError('Alias-configuration comparison failed')
alias.update(actual_surface_alias_activation_independently_instrumented=False,
             interpretation='Requested alias flags produce equal renderings; active surface aliasing is not independently certified.')
write('alias-configuration-controls.json', alias)
host = read(work / 'host-final/summary.json')
if host['status'] != 'PASS': raise RuntimeError('Host policy checks failed')
write('host-platform.json', host)
platform_log = (work / 'platform-unit.log').read_bytes()
if b'PASS radv_platform configurations=96' not in platform_log:
    raise RuntimeError('Android platform unit validation missing')
write('android-platform-unit.json', {'status': 'PASS', 'gpu_work_submitted': False,
    'result': platform_log.decode().strip(), 'source_log_sha256': sha(platform_log),
    'test_source_sha256': sha((root / 'quasar/tests/radv-platform-device.c').read_bytes()),
    'implementation_sha256': sha((root / 'quasar/src/quasar_radv_platform.c').read_bytes())})
audit_path = work / 'audit/final-reference-audit.json'
audit = read(audit_path)
write('source-comparison-audit.json', {k: v for k, v in audit.items() if k != 'files'} | {
    'files': [{'file': row['file'], 'matched_lines': row['matched_lines']} for row in audit['files']],
    'source_record_sha256': sha(audit_path.read_bytes())})
write('baseline.json', {'version': a.baseline_version, 'driver_sha256': baseline,
    'source': 'Published and previously delivered ' + a.baseline_version + ' library, verified again before staging'})
print(json.dumps({'seeded_executions': len(rows), 'broader_cases': len(records),
                  'equal_raster_scenes': len(scene_pairs), 'context_matches': audit['total']}))
