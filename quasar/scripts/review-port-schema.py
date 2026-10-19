"""Account for the last nine textual matches without making authorship claims."""
import argparse
import hashlib
import json
from pathlib import Path
from collections import Counter

p = argparse.ArgumentParser(description=__doc__)
for name in ['before', 'after', 'host', 'output']:
    p.add_argument('--' + name, type=Path, required=True)
a = p.parse_args()
before, after, host = [json.loads(path.read_bytes()) for path in [a.before, a.after, a.host]]
assert before['total'] == 9 and after['total'] == 0 and host['status'] == 'PASS'
rules = {
 'src/amd/common/ac_gpu_info.h': ('descriptor_schema', 'A named 32-bit descriptor-encoding contract replaces the enum field; offset and all compiler-key bytes preserved.'),
 'src/amd/vulkan/meta/radv_meta.h': ('meta_key_namespace', 'The same numeric enum slot identifies Quasar pipelines; a shared 12-byte key replaces the local BC-only key declaration.'),
 'src/amd/vulkan/radv_shader.h': ('hardware_key_schema', 'The complete eight-byte hardware key is extracted with its original notices; reserved bits remain named and preserved.'),
 'src/amd/vulkan/radv_cmd_buffer.c': ('register_layout_dispatch', 'A four-layout selector replaces the conditional chain; actual emitted register traces match.'),
 'src/compiler/nir/nir.h': ('nir_metadata_name', 'The existing one-bit flag is named for its GS copy-input behavior; this is metadata naming, not algorithm replacement.'),
 'src/compiler/spirv/vtn_variables.c': ('decoration_rule_dispatch', 'Three existing stage/decoration rules share a table and dispatcher; SDK identifiers, error messages and accepted stages remain.'),
 'src/vulkan/vulkan-android.sym': ('canonical_export_generation', 'The duplicate static maps are removed. The same required binary exports are generated from the existing generic and Android symbol lists.'),
}
rows = []
for file in before['files']:
    category, reason = rules[file['file']]
    for match in file['matches']:
        rows.append({'file': 'mesa/' + file['file'], 'prior_line': match['line'], 'text': match['text'],
            'decision': category, 'reason': reason})
report = {'date': '2026-10-19', 'before_matches': 9, 'after_matches': 0,
    'before_files': 7, 'after_files': 0, 'new_matches': 0, 'unreviewed_matches': 0,
    'decisions': dict(Counter(row['decision'] for row in rows)), 'fragments': rows,
    'host_result': host['result'], 'input_sha256': {path.name: hashlib.sha256(path.read_bytes()).hexdigest()
        for path in [a.before, a.after, a.host]},
    'limits': ['Zero is the result of the unchanged context comparator on its defined changed-Mesa scope.',
               'Standard symbols remain in the library and canonical source lists; schema/namespace changes are disclosed.',
               'No exclusive-authorship, clean-room or absence-of-shared-algorithm certification; history and notices remain.',
               'No BCn quality improvement, game/FPS, RAM-pressure or full CTS claim.']}
a.output.parent.mkdir(parents=True, exist_ok=True)
a.output.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'before': 9, 'after': 0, 'decisions': report['decisions']}))
