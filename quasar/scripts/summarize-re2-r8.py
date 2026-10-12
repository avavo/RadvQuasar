import argparse
import hashlib
import json
from pathlib import Path
import re
import statistics

parser = argparse.ArgumentParser()
parser.add_argument('--validation', type=Path, required=True)
args = parser.parse_args()
root = args.validation
control = root / 'controls'
native = root / 'native-controls'
records = []
for folder in [*sorted(control.glob('fallback-*')), *sorted(native.glob('native-*'))]:
    log = (folder / 'probe.log').read_text()
    assert 'bcn_pattern=PASS' in log and 'bcn_queries=PASS' in log and 'guard_violations=0' in log, folder
    assert (folder / 'before').read_bytes() == (folder / 'after').read_bytes(), folder
    records.append(dict(case=folder.name, status='PASS'))
assert len(records) == 14
req = (native / 'requirements/probe.log').read_text()
assert 'image_requirements_summary=PASS count=408 wrong=0' in req
alias_old = root / 'bc5-alias-baseline/astc-core-bc5-viewalias/bc5-viewalias.rgba'
alias_new = control / 'astc-core-bc5-viewalias/bc5-viewalias.rgba'
assert alias_new.read_bytes() == alias_old.read_bytes()
known_limit = dict(case='BC5 UNORM image with SNORM view', r7_vs_r8_exact=True,
    error_present=True, repaired=False, sha256=hashlib.sha256(alias_new.read_bytes()).hexdigest())
bench = {}
for log in sorted((root / 'bench').glob('*/probe.log')):
    text = log.read_text()
    assert 'guard_violations=0' in text
    assert (log.parent / 'before').read_bytes() == (log.parent / 'after').read_bytes()
    sample, version, run = log.parent.name.rsplit('-', 2)
    match = re.search(r'gpu_ms_per_operation=([\d.]+)', text)
    assert match, log
    bench.setdefault(sample, {}).setdefault(version, []).append(float(match[1]))
for sample, versions in bench.items():
    assert all(len(values) == 3 for values in versions.values())
    versions['median_r7_ms'] = statistics.median(versions['r7'])
    versions['median_r8_ms'] = statistics.median(versions['r8'])
    versions['r8_over_r7'] = versions['median_r8_ms'] / versions['median_r7_ms']
quality = json.loads((root / 'gpu-comparison/results.json').read_text())
assert quality['gpu_tested'] and quality['alpha_coverage_nonregression']
selected = [r for r in quality['records'] if r['case'].endswith('nrmr-mip0')]
result = dict(fallback_and_native_controls=records, image_requirements_cases=408,
    astc_upload_cases=len(json.loads((root / 'upload-oracle/results.json').read_text())['records']),
    actual_re2_asset_cases=len(quality['records']), normal_maps=selected,
    upload_benchmark=bench, known_limit=known_limit, gpu_tested=True, game_tested=False)
(root / 'validation-summary.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(dict(control_cases=len(records), requirement_cases=408,
    upload_cases=result['astc_upload_cases'], real_assets=len(quality['records']),
    performance={s:round(v['r8_over_r7'], 3) for s,v in bench.items()}, known_limit=known_limit), indent=2))
