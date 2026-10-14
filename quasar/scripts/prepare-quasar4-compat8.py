import argparse
import hashlib
import importlib.util
import json
from pathlib import Path

module=Path(__file__).resolve().parents[1]
profile=module/'radv-integration/magellan-quasar4-compat8'
parent_path=module/'radv-integration/magellan-quasar4-compat7/profile.json'
p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('--record',action='store_true');a=p.parse_args()
parent=json.loads(parent_path.read_text());profile.mkdir(parents=True,exist_ok=True)
spec=importlib.util.spec_from_file_location('replay',module/'scripts/verify-mesa-series.py')
replay=importlib.util.module_from_spec(spec);spec.loader.exec_module(replay);replay.SERIES=parent['series'][:]
delta='../magellan-quasar4-compat8/0011-color-cache-boundaries.patch'
if a.record:replay.verify(a.source.resolve(),profile/Path(delta).name,[])
replay.SERIES.append(delta);result=replay.verify(a.source.resolve())
result.update(profile='quasar4-compat8',parent_profile_sha256=hashlib.sha256(parent_path.read_bytes()).hexdigest(),
    pipeline_cache_abi=parent['pipeline_cache_abi'],radv_build_id_override=parent['radv_build_id_override'],
    implemented_optional_features=parent['implemented_optional_features'],
    unchanged_optional_unsupported_count=15,hardware_capability_increase=False,
    previous_device_tested_driver_sha256='8065addcdd0fd3df1f4c19da4fff1bb8b1cdfe37958f7ec9961597c0cac35fd4',
    color_cache_policy_device_validation='PENDING')
(profile/'profile.json').write_text(json.dumps(result,indent=2)+'\n')
print(f"compat8_source_replay=PASS patches={len(replay.SERIES)} files={len(result['files_lf_sha256'])}")
