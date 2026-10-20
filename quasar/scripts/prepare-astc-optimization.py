"""Pin exact-output BC5/BC7 ASTC encoder optimizations and their host comparison tools."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root / 'quasar/radv-integration/vendored-mesa-port-contract-r9-20261019/source.json'
destination = root / 'quasar/radv-integration/vendored-mesa-astc-opt-20261019/source.json'
expected = {'quasar/include/quasar_astc_bc5.h', 'quasar/include/quasar_astc_bc7_8x8.h',
            'quasar/shaders/quasar_bc_carrier.comp', 'quasar/shaders/quasar_bc7_astc8.comp'}
added = {'quasar/tools/astc-opt-host.cpp', 'quasar/scripts/test-astc-optimization.py',
         'quasar/scripts/prepare-astc-optimization.py'}
profile = json.loads(parent.read_bytes())
digest = lambda data: hashlib.sha256(data if b'\0' in data else data.replace(b'\r\n', b'\n')).hexdigest()
changed = set()
for name, previous in profile['repository_inputs_sha256'].items():
    actual = digest((root / name).read_bytes())
    if actual != previous:
        assert name in expected, name
        changed.add(name)
        profile['repository_inputs_sha256'][name] = actual
assert changed == expected, expected - changed
for name in added:
    assert name not in profile['repository_inputs_sha256']
    profile['repository_inputs_sha256'][name] = digest((root / name).read_bytes())
profile['repository_inputs_sha256'] = dict(sorted(profile['repository_inputs_sha256'].items()))
profile['profile'] = destination.parent.name
profile['derived_from'] = parent.parent.name
profile['parent_profile'] = {'path': parent.relative_to(root).as_posix(),
    'sha256': hashlib.sha256(parent.read_bytes()).hexdigest(),
    'changed_inputs': sorted(changed), 'added_inputs': sorted(added)}
profile['change'] = ('BC5 UNORM to ASTC 4x4 directly from BC palettes and selector histograms; '
    'BC7 ASTC 8x8 reuses endpoint decoding and projection invariants, fuses alpha bounds with '
    'anchor search and has a cheap solid-color check. Exact prior output on the recorded host '
    'corpus. Existing formats, defaults, program indices and dispatch/synchronization retained.')
profile['cache_identity_reason'] = ('Inherited ABI and option UUID tags. Changed embedded SPIR-V '
    'is hashed by vk_shader_module_hash, vk_pipeline_hash_shader_stage and radv_compute_pipeline_hash. '
    'The program/codec meta-object lookup is per-device memory; persistent pipeline lookup uses '
    'the shader hash. GPU behavior/performance validation intentionally omitted: user requested no ADB.')
destination.parent.mkdir(parents=True, exist_ok=False)
destination.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'status': 'PASS', 'changed': len(changed), 'added': len(added),
                  'pinned': len(profile['repository_inputs_sha256'])}))
