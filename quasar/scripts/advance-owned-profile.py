"""Freeze and replay a replacement block against its previously frozen parent."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('source', type=Path)
p.add_argument('parent', type=Path)
p.add_argument('profile', type=Path)
p.add_argument('patch_name')
p.add_argument('--owned', nargs='+', required=True)
p.add_argument('--cache-abi')
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
module = root / 'quasar'
parent_bytes = a.parent.read_bytes()
manifest = json.loads(parent_bytes)
a.profile.parent.mkdir(parents=True, exist_ok=True)
patch = a.profile.parent / a.patch_name
if a.profile.exists() or patch.exists():
    raise ValueError('Use a new profile and patch')
spec = importlib.util.spec_from_file_location('replay', module / 'scripts/verify-mesa-series.py')
replay = importlib.util.module_from_spec(spec)
spec.loader.exec_module(replay)
replay.SERIES = manifest['series'][:]
replay.verify(a.source, patch)
relative = '../' + a.profile.parent.name + '/' + patch.name
delta_bytes = patch.read_bytes()
if delta_bytes:
    replay.SERIES.append(relative)
else:
    patch.unlink()
result = replay.verify(a.source)
manifest.update(result)
manifest['profile'] = a.profile.parent.name.removeprefix('magellan-')
manifest['parent_profile_sha256'] = hashlib.sha256(parent_bytes).hexdigest()
manifest['changed_from_parent'] = sorted(name for name, digest in manifest['files_lf_sha256'].items()
                                       if digest != json.loads(parent_bytes)['files_lf_sha256'].get(name))
manifest['owned_block_inputs'] = a.owned
for name in a.owned:
    manifest['external_quasar_inputs'][name] = hashlib.sha256((root / name).read_bytes()).hexdigest()
manifest['radv_build_id_override'] = hashlib.sha1(
    manifest['profile'].encode() + parent_bytes + delta_bytes +
    b''.join((root / name).read_bytes() for name in a.owned)).hexdigest()
if a.cache_abi:
    manifest['pipeline_cache_abi'] = a.cache_abi
manifest['device_validation'] = {'status': 'PENDING', 'gpu_tested': False, 'game_tested': False, 'cts_tested': False}
a.profile.write_text(json.dumps(manifest, indent=2) + '\n')
print(f"profile=FROZEN name={manifest['profile']} patches={len(manifest['series'])} files={len(manifest['files_lf_sha256'])}")
