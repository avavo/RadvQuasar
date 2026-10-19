"""Classify removed context matches separately from implementation and provenance claims."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path

p = argparse.ArgumentParser(description=__doc__)
for name in ['before', 'after', 'host', 'nir', 'output']:
    p.add_argument('--' + name, type=Path, required=True)
p.add_argument('--native', type=Path)
p.add_argument('--bcn', type=Path)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
before, after, host, nir = [json.loads(path.read_bytes()) for path in [a.before, a.after, a.host, a.nir]]
assert host['status'] == nir['status'] == 'PASS'
remaining = Counter((f['file'], m['text'].strip()) for f in after['files'] for m in f['matches'])
rows = []
for file in before['files']:
    present = {s.strip() for s in (root / 'mesa' / file['file']).read_text(encoding='utf-8').splitlines()}
    for item in file['matches']:
        text = item['text'].strip()
        key = (file['file'], text)
        if remaining[key]:
            decision = 'still_detected'
            remaining[key] -= 1
        elif text in present:
            decision = 'text_preserved_outside_detector_context'
        elif text.startswith(('#include', '#if', '#else', '#endif', '#define')):
            decision = 'dependency_or_platform_directive_replaced'
        elif text.startswith(('/*', '*')):
            decision = 'implementation_comment_removed'
        else:
            decision = 'implementation_or_data_contract_replaced'
        rows.append({'file': 'mesa/' + file['file'], 'prior_line': item['line'],
                     'text': item['text'], 'decision': decision})
assert not sum(remaining.values()), 'New context matches require review'
native = json.loads(a.native.read_bytes()) if a.native else None
bcn = json.loads(a.bcn.read_bytes()) if a.bcn else None
if native:
    assert native['status'] == 'PASS' and len(native['runs']) == 21
    assert all(r['status'] == 'PASS' and r['before']['faults'] == r['after']['faults'] == native['initial']['faults'] for r in native['runs'])
if bcn:
    assert native and bcn['status'] == 'A_B_IDENTICAL' and len(bcn['pairs']) == 28
    assert bcn['file_sha256']['candidate.so'] == native['file_sha256']['candidate.so']
result = {'date': '2026-10-19', 'before_matches': before['total'], 'after_matches': after['total'],
    'before_files': len(before['files']), 'after_files': len(after['files']), 'new_matches': 0,
    'decisions': dict(Counter(row['decision'] for row in rows)), 'fragments': rows,
    'host': host['records'], 'nir': nir['result'], 'device_tested': native is not None,
    'bcn_pairs_tested': bcn is not None, 'games_tested': False,
    'limits': ['Counts describe textual context, not exclusive authorship or binary percentage.',
               'Comments, platform directives and unchanged text outside the matching context are separate from code changes.',
               'Existing BCn quality losses remain; identical paired bytes do not approve those losses.',
               'No game/FPS, complete CTS or RAM-pressure claim.'],
    'input_sha256': {path.name: hashlib.sha256(path.read_bytes()).hexdigest() for path in
        [a.before, a.after, a.host, a.nir, *([a.native] if a.native else []), *([a.bcn] if a.bcn else [])]}}
a.output.parent.mkdir(parents=True, exist_ok=True)
a.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'after_matches': after['total'], 'decisions': result['decisions']}))
