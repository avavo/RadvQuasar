"""Account for all 190 baseline fragments without treating textual matches as authorship."""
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
prior_review = root / 'data/devices/SM-S926B/2026-10-16-port-contract/public/context-review.json'
classification = json.loads(prior_review.read_bytes())
before, after = json.loads(a.before.read_bytes()), json.loads(a.after.read_bytes())
host = json.loads(a.host.read_bytes())
native = json.loads(a.native.read_bytes()) if a.native else None
if native:
    assert native['status'] == 'PASS' and not native['games_tested']
    assert len(native['runs']) == 9
    assert all(run['status'] == 'PASS' and run['exit_code'] == 0 and
               run['before']['faults'] == run['after']['faults'] == native['initial']['faults']
               for run in native['runs'])
categories = {(row['file'].removeprefix('mesa/'), item['text'].strip()): item['form']
              for row in classification['records'] for item in row['fragments']}
replaced = {
    'src/amd/common/ac_cmdbuf.h': 'quasar/include/quasar_register_policy.h',
    'src/amd/common/ac_gpu_info.c': 'quasar/include/quasar_gpu_policy.h',
    'src/amd/common/ac_surface.c': 'quasar/include/quasar_gpu_policy.h',
    'src/amd/vulkan/radv_cmd_buffer.c': 'quasar/include/quasar_gpu_policy.h',
}
changed_text = {
    'out->has_desc_resource_level = ((info->gfx_level >= GFX10 && info->gfx_level < GFX11) ||',
    'info->family == CHIP_GFX1156) &&',
    '!info->gfx11_shader_core;',
    'surf->cmask_size = 0;',
    'radeon_set_sh_reg(R_00B834_COMPUTE_PGM_HI, S_00B834_DATA(va >> 40));',
    'for (unsigned i = 0; i < MAX_RTS; i++) {',
    'sx_mrt_blend_opt[i] =',
    'S_028760_COLOR_COMB_FCN(V_028760_OPT_COMB_NONE) | S_028760_ALPHA_COMB_FCN(V_028760_OPT_COMB_NONE);',
}
rows = []
for entry in before['files']:
    name = entry['file']
    for match in entry['matches']:
        text = match['text'].strip()
        category = categories[(name, text)]
        implementation = None
        if category == 'UPSTREAM_ANDROID_HEADER':
            decision = 'preserve_upstream_header'
            reason = 'Google/Android header, public sync interface and license; not a Jim implementation.'
        elif category == 'INCLUDE_BUILD_OR_DOCUMENTATION':
            decision = 'preserve_dependency_or_notice'
            reason = 'Dependency/build directive, hardware definition or historical notice; no algorithm to reimplement.'
        elif name in replaced and (text in changed_text or name == 'src/amd/common/ac_cmdbuf.h'):
            decision = 'reimplemented_policy'
            reason = 'PM4, resource-level, CMASK, program address or blend policy now uses the tested Quasar implementation.'
            implementation = replaced[name]
        elif category == 'ABI_CAPABILITY_OR_HARDWARE_BINDING':
            decision = 'preserve_interface_or_hardware_binding'
            reason = 'Retain the required field, register value, capability declaration or standard API call; provenance remains.'
        else:
            decision = 'preserve_existing_local_or_standard_integration'
            reason = 'Common control flow or integration with an already-local Quasar policy/standard Mesa API; changing spelling would not replace an implementation.'
        rows.append({'file': 'mesa/' + name, 'baseline_line': match['line'], 'text': match['text'],
                     'prior_category': category, 'decision': decision, 'reason': reason,
                     'implementation': implementation})
assert len(rows) == before['total'] == 190
counts = dict(Counter(row['decision'] for row in rows))
assert counts['reimplemented_policy'] == 10
assert host['status'] == 'PASS' and not host['gpu_work_submitted']
result = {
    'date': '2026-10-19',
    'scope': 'Complete disposition of the 190 baseline textual fragments; no exclusive-authorship or clean-room claim.',
    'baseline_commit': host['baseline_commit'],
    'reference_commit': before['reference_commit'],
    'before': {'matches': before['total'], 'files': len(before['files']),
               'profile_sha256': before['profile_sha256']},
    'after': {'matches': after['total'], 'files': len(after['files']),
              'profile_sha256': after['profile_sha256']},
    'decisions': counts,
    'additional_reimplementation': {
        'name': 'Linear-clear planner', 'implementation': 'quasar/include/quasar_linear_clear.h',
        'reason': 'The active clear optimization was historically adapted from Jim; it was outside the 190-match detector result. Source integration and planning are now separately tested against the actual baseline function.',
    },
    'host_test_results': host['records'],
    'device_tested': native is not None,
    'games_tested': False,
    'native_report': a.native.name if a.native else None,
    'limits': ['Headers and mandatory bindings are deliberately preserved.',
               'The detector can miss moved or rewritten derivatives; fewer matches do not establish independent origin.',
               'Actual driver functions run with mocked external dependencies in the host tests.',
               'Focused USB native controls pass; no game/FPS result is claimed.' if native else
               'No native validation report supplied; host checks do not establish GPU or game behavior.'],
    'input_sha256': {str(path.name): hashlib.sha256(path.read_bytes()).hexdigest()
                     for path in [a.before, a.after, a.host, prior_review, *([a.native] if a.native else [])]},
    'fragments': rows,
}
a.output.parent.mkdir(parents=True, exist_ok=True)
a.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'reviewed_fragments': len(rows), 'decisions': counts, 'remaining_matches': after['total']}))
