"""Apply the authoritative Compat5 patch to an exact Throughput4 source tree."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument('source',type=Path)
args=ap.parse_args()
module=Path(__file__).resolve().parents[1]
source=args.source.resolve()
parent=json.loads((module/'radv-integration/magellan-quasar4-throughput4/profile.json').read_text())
for name,expected in parent['files_lf_sha256'].items():
    actual=hashlib.sha256((source/name).read_bytes().replace(b'\r\n',b'\n')).hexdigest()
    if actual!=expected:raise ValueError('Not the verified parent: '+name)
patch=module/'radv-integration/magellan-quasar4-compat5/0008-occlusion-async-present-compatibility.patch'
subprocess.run(['git','-C',str(source),'apply','--check',str(patch)],check=True)
subprocess.run(['git','-C',str(source),'apply',str(patch)],check=True)
print('compat5_patch_applied=1 additional_gpu_validation_pending=1')
