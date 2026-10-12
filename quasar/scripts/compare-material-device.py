import argparse
import json
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument('directory', type=Path)
args = parser.parse_args()
groups = []
for group, required in [('native', 80), ('rgba', 10), ('astc', 30), ('fallback', 40)]:
    records = []
    for actual in sorted((args.directory / f'{group}-quasar').glob('*.rgba')):
        reference = args.directory / f'{group}-stock' / actual.name
        if not reference.is_file():
            continue
        want, got = reference.read_bytes(), actual.read_bytes()
        if len(want) != len(got):
            raise ValueError(f'Length mismatch: {actual}')
        errors = [abs(a-b) for a, b in zip(want, got)]
        records.append({'case': actual.stem, 'byte_identical': want == got,
                        'max_error': max(errors), 'mae': sum(errors)/len(errors),
                        'alpha_mae': sum(errors[3::4]) / len(errors[3::4]),
                        'components_over_2': sum(error > 2 for error in errors)})
    result = {'group': group, 'count': len(records), 'expected_count': required,
              'complete': len(records) == required,
              'identical': sum(r['byte_identical'] for r in records),
              'max_error': max((r['max_error'] for r in records), default=None),
              'records': records}
    groups.append(result)
    print(json.dumps({key: value for key, value in result.items() if key != 'records'}))
    for record in records:
        if record['max_error'] > 2:
            print(json.dumps(record))
report = {'scope': 'Sampling/material operations on synthetic textures; not gameplay', 'groups': groups}
(args.directory / 'comparison.json').write_text(json.dumps(report, indent=2) + '\n')
