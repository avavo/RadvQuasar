"""Record and replay the Compat5 fixes and compatibility candidates over Throughput4.
GPU-tested changes and prepared-only changes are recorded separately.
"""
import argparse
import difflib
import hashlib
import importlib.util
import json
from pathlib import Path

MODULE = Path(__file__).resolve().parents[1]
PROFILE = MODULE / 'radv-integration/magellan-quasar4-compat5'
PARENT = MODULE / 'radv-integration/magellan-quasar4-throughput4/profile.json'
DELTA = '../magellan-quasar4-compat5/0008-occlusion-async-present-compatibility.patch'

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('source', type=Path)
    ap.add_argument('--record', action='store_true', help='Record changes against verified saved parent blobs')
    args = ap.parse_args()
    source = args.source.resolve()
    parent = json.loads(PARENT.read_text())
    PROFILE.mkdir(parents=True, exist_ok=True)
    spec = importlib.util.spec_from_file_location('replay', MODULE / 'scripts/verify-mesa-series.py')
    replay = importlib.util.module_from_spec(spec); spec.loader.exec_module(replay)
    replay.SERIES = parent['series'][:]
    if args.record:
        replay.verify(source, PROFILE / Path(DELTA).name)
    replay.SERIES.append(DELTA)
    result = replay.verify(source)
    result.update({
        'profile': 'quasar4-compat5',
        'parent_profile_sha256': hashlib.sha256(PARENT.read_bytes()).hexdigest(),
        'radv_build_id_override': parent['radv_build_id_override'],
        'experimental_abi_version': 1,
        'device_validated_before_adb_disconnection': ['occlusion_counter_protocol', 'asynchronous_presentation_materialization_guard'],
        'gpu_validation_status': 'ADDITIONAL_COMPATIBILITY_CANDIDATES_PENDING',
        'no_clock_or_thermal_override': True,
    })
    (PROFILE / 'profile.json').write_text(json.dumps(result, indent=2)+'\n', encoding='utf8')
    print(f"compat5_source_replay=PASS patches={len(replay.SERIES)} files={len(result['files_lf_sha256'])}")

if __name__ == '__main__': main()
