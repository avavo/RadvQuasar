"""Publish reviewed experiment summaries without modifying raw laboratory evidence."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--output', type=Path, default=root / 'docs/reports/validation-20261018')
args = parser.parse_args()
out = args.output.resolve()
out.mkdir(parents=True, exist_ok=True)
identifiers = [os.environ.get('QUASAR_DEVICE_SERIAL', '')]
sha = lambda data: hashlib.sha256(data).hexdigest()

def clean(value, key=''):
    if key.lower() in {'serial', 'device_serial', 'android_id', 'adb_target'}:
        return '[DEVICE_IDENTIFIER]'
    if isinstance(value, dict):
        return {k: clean(v, k) for k, v in value.items()}
    if isinstance(value, list):
        return [clean(v) for v in value]
    if isinstance(value, str):
        for identifier in identifiers:
            if identifier:
                value = value.replace(identifier, '[DEVICE_SERIAL]')
        value = re.sub(r'192\.168\.\d+\.\d+(?::\d+)?', '[ADB_TARGET]', value)
        value = value.replace('C:\\Users\\usuario', '[HOST_USER]').replace('C:/Users/usuario', '[HOST_USER]')
    return value

selected = [
    'artifacts/bcn-options-20261017/run01/summary.json',
    'artifacts/bcn-followup-20261017/summary.json',
    'artifacts/bcn-round2-20261017/summary.json',
    'artifacts/bcn-round3-20261017/summary.json',
    'artifacts/bcn-r4-20261017/controls04/results.json',
    'artifacts/re4-auto-profile-20261018/validation.json',
    'artifacts/re4-startup-20261018/driver-reengine-validation.json',
    'quasar/build-v045-20261017/focused-checks/results.json',
]
entries = []
for name in selected:
    source = root / name
    raw = source.read_bytes()
    data = clean(json.loads(raw.decode('utf-8-sig')))
    data['_publication'] = {'original_sha256': sha(raw), 'original_local_path': name,
        'derivative': True, 'hashes_in_report': 'Original laboratory artifacts unless otherwise marked'}
    blob = (json.dumps(data, indent=2, ensure_ascii=False) + '\n').encode()
    target = out / name
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(blob)
    entries.append({'path': target.relative_to(out).as_posix(), 'original_sha256': sha(raw),
                    'derivative_sha256': sha(blob)})

for name in ['windows', 'case-spaces', 'unix', 'bare', 'neighbor', 'other-game', 'directory',
             'override', 'explicit-empty', 'legacy-override', 'parent', 'frontface', 'shared-array']:
    source = root / 'artifacts/re4-auto-profile-20261018' / (name + '.log')
    raw = source.read_bytes()
    blob = clean(raw.decode('utf-8')).replace('\r\n', '\n').encode()
    target = out / 're4-auto-native-logs' / source.name
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(blob)
    entries.append({'path': target.relative_to(out).as_posix(), 'original_sha256': sha(raw),
                    'derivative_sha256': sha(blob), 'synthetic_probe_log': True})

publication = {'date': '2026-10-18', 'timezone': 'America/Sao_Paulo',
    'policy': 'Reviewed JSON summaries and synthetic probe logs; raw game captures and binaries remain local',
    'sanitization': ['Device identifiers, private ADB addresses and host user paths redacted'],
    'entries': entries}
(out / 'publication.json').write_text(json.dumps(publication, indent=2) + '\n', encoding='utf-8', newline='\n')
print('published_checkpoint=PASS entries=' + str(len(entries)))
