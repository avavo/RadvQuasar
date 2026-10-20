"""Pin the BC7 default policy, the existing BCn mutex fix and the separate HDR prototype."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root / 'quasar/radv-integration/vendored-mesa-bcn-prepare-memory-20261020/source.json'
destination = root / 'quasar/radv-integration/vendored-mesa-bc7-default-20261020/source.json'
expected = {'mesa/src/amd/vulkan/radv_formats.c', 'mesa/src/amd/vulkan/radv_physical_device.c',
            'quasar/include/quasar_bc_format.h', 'quasar/include/quasar_astc_hdr.h'}
added = {'quasar/scripts/prepare-bc7-default.py', 'quasar/scripts/test-bc7-default-policy.py',
         'quasar/scripts/compare-bc6-astc-hdr-r3.py', 'quasar/scripts/run-bc7-default-device.py',
         'quasar/tools/vk-buffer-marker-contract-probe.c', 'quasar/tools/vk-interlock-contract-v2-probe.c',
         'quasar/tools/bc6-astc-hdr-host.cpp', 'quasar/shaders/quasar_bc6_astc_hdr_test.comp',
         'quasar/scripts/test-bc6-astc-hdr.py', 'quasar/scripts/astc-hdr-exr.py',
         'quasar/tools/vk-bc6-astc-hdr-compute.c', 'quasar/tools/vk-bc7-astc8-allocation-probe.c',
         'quasar/tools/vk-cache-identity-probe.c'}
profile = json.loads(parent.read_bytes())
digest = lambda data: hashlib.sha256(data if b'\0' in data else data.replace(b'\r\n', b'\n')).hexdigest()
changed = set()
for name, prior in list(profile['repository_inputs_sha256'].items()):
    actual = digest((root / name).read_bytes())
    if actual != prior:
        assert name in expected, name
        changed.add(name)
        profile['repository_inputs_sha256'][name] = actual
for name in expected - changed:
    assert name not in profile['repository_inputs_sha256'], name
    profile['repository_inputs_sha256'][name] = digest((root / name).read_bytes())
    added.add(name)
for name in added:
    profile['repository_inputs_sha256'][name] = digest((root / name).read_bytes())
profile['repository_inputs_sha256'] = dict(sorted(profile['repository_inputs_sha256'].items()))
profile['profile'] = destination.parent.name
profile['derived_from'] = parent.parent.name
profile['parent_profile'] = {'path': parent.relative_to(root).as_posix(),
    'sha256': hashlib.sha256(parent.read_bytes()).hexdigest(),
    'changed_inputs': sorted(changed), 'added_inputs': sorted(added)}
profile['change'] = 'BC7 uses BC3 by default in mode 1, with compatible shared storage enabled by default. Explicit ASTC8 overrides BC3 and disables BC7 alias. The cold BCn compilation mutex fix is inherited. The separate BC6H ASTC HDR prototype reuses interpolated palettes without changing output bytes; it is not integrated into native texture sampling. No unvalidated extension is enabled.'
profile['cache_identity_reason'] = 'New quasar-bc7-default-bc3-astc8-priority-v1 tag on Xclipse 940 separates the changed default and override policy. ASTC8 retains its own additional tag.'
assert not destination.exists()
destination.parent.mkdir(parents=True, exist_ok=True)
destination.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'changed': sorted(changed), 'added': len(added), 'pinned': len(profile['repository_inputs_sha256'])}))
