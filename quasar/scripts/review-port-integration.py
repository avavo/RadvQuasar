"""Record second-round changes, separating replaced code from detector-context changes."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--before', type=Path, required=True)
p.add_argument('--after', type=Path, required=True)
p.add_argument('--host', type=Path, required=True)
p.add_argument('--native', type=Path)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
before, after, host = (json.loads(p.read_bytes()) for p in (a.before, a.after, a.host))
remaining = Counter((f['file'], m['text'].strip()) for f in after['files'] for m in f['matches'])
rows = []
for file in before['files']:
    current = {s.strip() for s in (root / 'mesa' / file['file']).read_text(encoding='utf-8').splitlines()}
    for fragment in file['matches']:
        key = file['file'], fragment['text'].strip()
        if remaining[key]:
            decision = 'still_context_match'
            remaining[key] -= 1
        elif key[1] in current:
            decision = 'context_only_change_text_preserved'
        else:
            decision = 'implementation_replaced'
        rows.append({'file': 'mesa/' + file['file'], 'prior_line': fragment['line'],
                     'text': fragment['text'], 'decision': decision})
new = sum(remaining.values())
assert host['status'] == 'PASS' and not host['gpu_work_submitted']
native = json.loads(a.native.read_bytes()) if a.native else None
if native:
    assert native['status'] == 'PASS' and len(native['runs']) == 19
    assert all(r['status'] == 'PASS' and r['exit_code'] == 0 for r in native['runs'])
result = {'date': '2026-10-19', 'before_matches': before['total'], 'after_matches': after['total'],
          'before_files': len(before['files']), 'after_files': len(after['files']),
          'decisions': dict(Counter(r['decision'] for r in rows)), 'new_context_matches': new,
          'host_configurations': len(host['records']), 'host_test_results': host['records'],
          'device_tested': native is not None, 'games_tested': False,
          'scope': 'DRM admission, GPU identity/tiling, texture and geometry capabilities, BO cache/import ownership and shader-cache defaults.',
          'limits': ['Textual coincidences do not measure exclusive authorship or binary percentages.',
                     'Preserved comments and common statements can disappear from the detector solely because the surrounding block changed.',
                     'Host dependency stubs and focused native controls do not establish game compatibility or FPS gains.'],
          'input_sha256': {path.name: hashlib.sha256(path.read_bytes()).hexdigest()
                           for path in [a.before, a.after, a.host, *([a.native] if a.native else [])]},
          'fragments': rows}
a.output.parent.mkdir(parents=True, exist_ok=True)
a.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'decisions': result['decisions'], 'after_matches': after['total'], 'new_matches': new}))
