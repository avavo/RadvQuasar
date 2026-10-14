import argparse
import hashlib
import importlib.util
import json
from pathlib import Path

MODULE=Path(__file__).resolve().parents[1]
PROFILE=MODULE/'radv-integration/magellan-quasar4-compat6'
PARENT=MODULE/'radv-integration/magellan-quasar4-compat5/profile.json'
DELTA='../magellan-quasar4-compat6/0009-mesh-count-guard-rgb32-pvrtc1.patch'
NEW=['src/amd/vulkan/meta/'+name for name in ['radv_meta_pvrtc_decode.c','pvrtc1_decoder.comp',
    'pvrtc1_decode.glslinc','pvrtc1_decode.LICENSE']]

def main():
    p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('--record',action='store_true');a=p.parse_args()
    source=a.source.resolve();parent=json.loads(PARENT.read_text());PROFILE.mkdir(parents=True,exist_ok=True)
    spec=importlib.util.spec_from_file_location('replay',MODULE/'scripts/verify-mesa-series.py')
    replay=importlib.util.module_from_spec(spec);spec.loader.exec_module(replay);replay.SERIES=parent['series'][:]
    if a.record:replay.verify(source,PROFILE/Path(DELTA).name,NEW)
    replay.SERIES.append(DELTA);result=replay.verify(source)
    result.update(profile='quasar4-compat6',parent_profile_sha256=hashlib.sha256(PARENT.read_bytes()).hexdigest(),
        radv_build_id_override=parent['radv_build_id_override'],experimental_abi_version=1,
        pipeline_cache_abi='quasar-format-abi-pvrtc1-rgb32-v1',
        gpu_validation_status='COMPAT6_GPU_VALIDATION_PENDING',no_clock_or_thermal_override=True,
        implemented_candidates=['Xclipse mesh indirect execution through GPU-generated direct draws; native indirect opcode bypassed',
            'Xclipse taskShader remains false after SGPU rejected the gang submission',
            'Xclipse mesh/task indirect count zero guard on both engines',
            'DGC task/mesh exclusion while the indirect-count workaround is required',
            'Correct R16_UINT and R32_UINT component copies for RGB16/RGB32',
            'Emulated RGB32 transfers bypass native 96-bit image addressing',
            'RGB32 optimal images while preserving native linear tiling',
            'Automatic GPU PVRTC1 decoding on buffer/memory/image copies, with compressed shadow data',
            'PVRTC1 mipmaps, arrays, sRGB and alpha; PVRTC2 remains unsupported'],
        inherited_gpu_verified_fixes=parent['device_validated_before_adb_disconnection'],
        inherited_gpu_verified_binary_sha256='4ecb9e5eea45bddb085d4b92f3f0623bb9b729533bc431a1b26f68c777d4a0a6')
    (PROFILE/'profile.json').write_text(json.dumps(result,indent=2)+'\n')
    print(f"compat6_source_replay=PASS patches={len(replay.SERIES)} files={len(result['files_lf_sha256'])}")

if __name__=='__main__':main()
