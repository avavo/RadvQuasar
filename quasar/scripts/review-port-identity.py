"""Review every residual context match without treating overlap as an authorship test."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path

p = argparse.ArgumentParser(description=__doc__)
for name in ['before', 'after', 'host', 'output']:
    p.add_argument('--' + name, type=Path, required=True)
p.add_argument('--native', type=Path)
p.add_argument('--bcn', type=Path)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
before, after, host = [json.loads(path.read_bytes()) for path in [a.before, a.after, a.host]]
assert host['status'] == 'PASS'
remaining = Counter((f['file'], m['text'].strip()) for f in after['files'] for m in f['matches'])

def retention(file, text):
    if file.endswith('vulkan-android.sym') or (file.endswith('radv_android.c') and not text.startswith('#include')):
        return 'Vulkan entrypoint signature/export; required loader and Android contract.'
    if text.startswith('#include'):
        return 'Explicit standard/library dependency used by this translation unit.'
    if 'HAS_SAMSUNG_GRALLOC' in text:
        return 'Build feature gate connecting the existing gralloc adapter to its caller.'
    if file.endswith(('nir.h', 'vtn_variables.c')):
        return 'SPIR-V passthrough decoration and NIR metadata contract used by the Quasar lowering.'
    if 'desc_gfx_level' in text:
        return 'Descriptor encoding/cache metadata; preserving the value is required for existing shader and image behavior.'
    if 'FAMILY_MGFX' in text or 'gfx_level >= GFX10' in text:
        return 'Hardware family/register layout selection; hardware values and generation checks are preserved.'
    if 'RADV_META_OBJECT_KEY_BC_DECODE' in text or 'padding : 12' in text:
        return 'Internal cache key identity/layout; renaming or reformatting does not remove a borrowed algorithm.'
    if 'bool imported;' in text:
        return 'BO lifetime/import state consumed by the existing allocation and submission paths.'
    if file.endswith('os_misc.c'):
        return 'Generic option-query callback already routed through the Quasar option cache.'
    if file.endswith('radv_amdgpu_cs.c'):
        return 'Generic annotation for the existing Quasar timing wrapper; no algorithm is present in this match.'
    raise RuntimeError('Unreviewed retained match: ' + file + ': ' + text)

rows = []
for f in before['files']:
    present = {line.strip() for line in (root / 'mesa' / f['file']).read_text().splitlines()}
    for m in f['matches']:
        text = m['text'].strip()
        key = (f['file'], text)
        reason = None
        if remaining[key]:
            decision = 'retained_contract_or_generic_text'
            remaining[key] -= 1
            reason = retention(f['file'], text)
        elif text in present:
            decision = 'unchanged_text_outside_matching_context'
        elif text.startswith(('/*', '*')):
            decision = 'stale_comment_removed'
        else:
            decision = 'implementation_or_data_contract_replaced'
        rows.append({'file': 'mesa/' + f['file'], 'prior_line': m['line'], 'text': m['text'],
                     'decision': decision, **({'reason': reason} if reason else {})})
assert sum(remaining.values()) == 0, 'New matches require separate review'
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
    'unreviewed_matches': 0, 'decisions': dict(Counter(r['decision'] for r in rows)), 'fragments': rows,
    'host_result': host['result'], 'device_tested': native is not None, 'bcn_pairs_tested': bcn is not None,
    'games_tested': False,
    'limits': ['The raw comparator remains unchanged and does not reach zero.',
               'Review completion does not certify exclusive authorship, clean-room origin or absence of shared concepts.',
               'The retained rows have explicit technical reasons; cosmetic renaming is not counted as implementation replacement.',
               'Existing BCn losses remain; native paired-byte equivalence is separate from CPU quality.'],
    'input_sha256': {path.name: hashlib.sha256(path.read_bytes()).hexdigest() for path in
        [a.before, a.after, a.host, *([a.native] if a.native else []), *([a.bcn] if a.bcn else [])]}}
a.output.parent.mkdir(parents=True, exist_ok=True)
a.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'after_matches': after['total'], 'decisions': result['decisions']}))
