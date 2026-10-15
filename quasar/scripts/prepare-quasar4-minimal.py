"""Apply and verify the pinned final minimal series in a clean Mesa checkout."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('source',type=Path)
p.add_argument('output',type=Path)
p.add_argument('--verify-only',action='store_true')
a=p.parse_args()
module=Path(__file__).resolve().parents[1]
profile=module/'radv-integration/magellan-quasar4-minimal/profile.json'
manifest=json.loads(profile.read_text())
source=a.source.resolve()
if a.output.exists(): raise ValueError('Choose a new verification output')
if set(manifest['series'])!=set(manifest['patch_sha256']):
    raise ValueError('Every applied patch must be pinned')
patches=[]
for name in manifest['series']:
    path=(profile.parent/name).resolve()
    if hashlib.sha256(path.read_bytes()).hexdigest()!=manifest['patch_sha256'][name]:
        raise ValueError('Patch changed: '+name)
    patches.append(path)
if not a.verify_only:
    head=subprocess.check_output(['git','-C',str(source),'rev-parse','HEAD'],text=True).strip()
    if head!=manifest['base']: raise ValueError('Use the pinned Mesa base')
    if subprocess.check_output(['git','-C',str(source),'status','--porcelain'],text=True).strip():
        raise ValueError('Use a clean isolated checkout')
    for patch in patches:
        command=['git','-c','core.autocrlf=false','-C',str(source),'apply']
        subprocess.run([*command,'--check',str(patch)],check=True)
        subprocess.run([*command,str(patch)],check=True)
spec=importlib.util.spec_from_file_location('replay',module/'scripts/verify-mesa-series.py')
replay=importlib.util.module_from_spec(spec);spec.loader.exec_module(replay)
replay.SERIES=manifest['series'][:]
result=replay.verify(source)
for key in ['files_lf_sha256','patch_sha256']:
    if result[key]!=manifest[key]: raise ValueError('Source replay differs: '+key)
result['profile']='quasar4-minimal'
a.output.parent.mkdir(parents=True,exist_ok=True)
a.output.write_text(json.dumps(result,indent=2)+'\n')
print(f'minimal_source=PASS patches={len(patches)}')
