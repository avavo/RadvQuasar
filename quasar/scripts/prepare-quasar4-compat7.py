import argparse
import hashlib
import importlib.util
import json
from pathlib import Path

module=Path(__file__).resolve().parents[1]
profile=module/'radv-integration/magellan-quasar4-compat7'
parent_path=module/'radv-integration/magellan-quasar4-compat6/profile.json'
p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('--record',action='store_true');a=p.parse_args()
parent=json.loads(parent_path.read_text());profile.mkdir(parents=True,exist_ok=True)
spec=importlib.util.spec_from_file_location('replay',module/'scripts/verify-mesa-series.py')
replay=importlib.util.module_from_spec(spec);spec.loader.exec_module(replay);replay.SERIES=parent['series'][:]
delta='../magellan-quasar4-compat7/0010-limited-optional-dynamic-raster-states.patch'
if a.record:replay.verify(a.source.resolve(),profile/Path(delta).name,[])
replay.SERIES.append(delta);result=replay.verify(a.source.resolve())
result.update(profile='quasar4-compat7',parent_profile_sha256=hashlib.sha256(parent_path.read_bytes()).hexdigest(),
    pipeline_cache_abi=parent['pipeline_cache_abi'],radv_build_id_override=parent['radv_build_id_override'],
    implemented_optional_features={'extendedDynamicState3RasterizationStream':{'rasterization_streams':[0],
        'transformFeedbackRasterizationStreamSelect':False},
        'extendedDynamicState3ExtraPrimitiveOverestimationSize':{'maximum':0.0,'granularity':0.0}},
    unchanged_optional_unsupported_count=15,hardware_capability_increase=False,
    previous_device_tested_driver_sha256='ff2d1710052fbab7f853ee79bc4856137cd5159e2840c609b9d4f1826c39cc82')
(profile/'profile.json').write_text(json.dumps(result,indent=2)+'\n')
print(f"compat7_source_replay=PASS patches={len(replay.SERIES)} files={len(result['files_lf_sha256'])}")
