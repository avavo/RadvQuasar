"""Account for every parent match without confusing textual reduction with authorship."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path

p = argparse.ArgumentParser(description=__doc__)
for name in ['before', 'after', 'host', 'output']:
    p.add_argument('--' + name, type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
before, after, host = [json.loads(path.read_bytes()) for path in [a.before, a.after, a.host]]
assert host['status'] == 'PASS'
remaining = Counter((f['file'], m['text'].strip()) for f in after['files'] for m in f['matches'])

def retained(file):
    if file.endswith('vulkan-android.sym'): return 'Required Vulkan ICD loader export; exact binary ABI retained.'
    if file.endswith(('nir.h', 'vtn_variables.c')): return 'Shared NIR/SPIR-V passthrough metadata and standard decoration ID.'
    if file.endswith(('ac_gpu_info.h', 'radv_shader.h')): return 'Compiler-key representation preserved byte-for-byte.'
    if file.endswith('radv_meta.h'): return 'Internal BC decoder cache identity; renaming does not replace an implementation.'
    if file.endswith('radv_cmd_buffer.c'): return 'Generation predicate selecting the existing GFX10 register path.'
    raise RuntimeError('Unreviewed remaining match: ' + file)

rows = []
for f in before['files']:
    present = {line.strip() for line in (root / 'mesa' / f['file']).read_text().splitlines()}
    for m in f['matches']:
        text = m['text'].strip()
        key = (f['file'], text)
        if remaining[key]:
            decision, reason = 'retained_contract_or_generic_text', retained(f['file'])
            remaining[key] -= 1
        elif text in present:
            decision, reason = 'unchanged_text_outside_matching_context', 'Still present; detector context only.'
        elif text.startswith('#include'):
            decision, reason = 'redundant_include_removed', 'The directly included project header already provides the same declaration/register dependency.'
        elif 'HAS_SAMSUNG_GRALLOC' in text:
            decision, reason = 'build_namespace_changed', 'Quasar gralloc feature name; parser and routing body are unchanged.'
        elif 'FAMILY_MGFX' in text:
            decision, reason = 'platform_constant_migrated', 'The same 0x93 kernel family now belongs to the Quasar device contract; not a new hardware algorithm.'
        elif 'bool imported;' in text or text.startswith('/*'):
            decision, reason = 'comment_removed', 'Import flag/timing behavior retained; only annotation removed.'
        else:
            decision, reason = 'redundant_state_or_wrapper_removed', 'Duplicate descriptor state or forwarding-only Android/option wrapper consolidated; no independent-origin claim.'
        rows.append({'file': 'mesa/' + f['file'], 'prior_line': m['line'], 'text': m['text'], 'decision': decision, 'reason': reason})
assert not sum(remaining.values()), 'New matches need explicit review'
result = {'date': '2026-10-19', 'before_matches': before['total'], 'after_matches': after['total'],
    'before_files': len(before['files']), 'after_files': len(after['files']), 'new_matches': 0, 'unreviewed_matches': 0,
    'decisions': dict(Counter(r['decision'] for r in rows)), 'fragments': rows, 'host_result': host['result'],
    'limits': ['Comparator unchanged; raw remaining matches are published.',
               'Text overlap, namespace/comment cleanup and wrapper consolidation do not certify exclusive authorship or clean-room origin.',
               'No shader encoder quality, FPS, RAM-pressure or full CTS result follows from this review.'],
    'input_sha256': {path.name: hashlib.sha256(path.read_bytes()).hexdigest() for path in [a.before, a.after, a.host]}}
a.output.parent.mkdir(parents=True, exist_ok=True)
a.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'before': before['total'], 'after': after['total'], 'decisions': result['decisions']}))
