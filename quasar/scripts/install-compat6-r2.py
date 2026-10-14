"""Install the exact device-tested AdrenoTools package in container 1."""
import os
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import time
import zipfile

root=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser()
p.add_argument('--package-directory',type=Path,default=root/'packages/quasar940-adrenotools/quasar4-compat6-r2-20261013')
p.add_argument('--label',default='compat6-r2')
a=p.parse_args()
out=a.package_directory.resolve()
if not re.fullmatch(r'[a-z0-9-]+',a.label):raise SystemExit('Unsafe installation label')
adb_path='C:/Users/usuario/Downloads/platform-tools/adb.exe'
app='com.winlator.vanilla'


def adb(*args):
    return subprocess.check_output([adb_path,'-s',os.environ['QUASAR_ADB_SERIAL'],*args],timeout=30)


def shell(command):
    return adb('shell','run-as '+app+' sh -c '+shlex.quote(command))


names=adb('shell','ps -A -o NAME')
if re.search(rb'wineserver|GhostOfTsushima[.]exe|RE2[.]exe|RDR2[.]exe|Cuphead[.]exe',names,re.I):
    raise SystemExit('Game active; cannot replace container configuration')
manifest=json.loads((out/'manifest.json').read_text())
if manifest['status']!='GPU_TARGETED_PASS_KNOWN_SCENE_ISSUES' or not manifest['gpu_tested_this_binary']:
    raise SystemExit('Targeted device validation missing')
meta=json.loads((out/'meta.json').read_text());name=meta['name']
if not re.fullmatch(r'[A-Za-z0-9 _-]+',name):raise SystemExit('Unsafe driver name')
driver_folder='files/contents/adrenotools/'+name
validation=root/manifest.get('device_validation_path','data/devices/SM-S926B/2026-10-13-compat6-device/validation.json')
if hashlib.sha256(validation.read_bytes()).hexdigest()!=manifest['device_validation_sha256']:
    raise SystemExit('Validation changed')
zip_name=manifest.get('zip_name','Quasar-v0.2.6-quasar4-compat6-r2-AdrenoTools.zip')
if Path(zip_name).name!=zip_name:raise SystemExit('Unsafe ZIP filename')
for filename,digest in [('vulkan.quasar.so',manifest['driver_sha256']),
    (zip_name,manifest['zip_sha256'])]:
    if hashlib.sha256((out/filename).read_bytes()).hexdigest()!=digest:raise SystemExit('Local package changed')
with zipfile.ZipFile(out/zip_name) as archive:
    if archive.namelist()!=['meta.json','vulkan.quasar.so']:raise SystemExit('Invalid AdrenoTools layout')
    for filename in archive.namelist():
        if archive.read(filename)!=(out/filename).read_bytes():raise SystemExit('Unpacked package differs')
stamp=str(int(time.time()))
exists=shell('if test -d '+shlex.quote(driver_folder)+'; then echo yes; fi').strip()==b'yes'
if exists:
    if shell('sha256sum '+shlex.quote(driver_folder+'/vulkan.quasar.so')).decode().split()[0]!=manifest['driver_sha256']:
        raise SystemExit('Another binary already uses this driver name')
else:
    temporary=driver_folder+'.install-'+stamp
    shell('mkdir -p '+shlex.quote(temporary))
    for filename in ['meta.json','vulkan.quasar.so']:
        local=out/filename;shared='/data/local/tmp/quasar-compat6/install-'+filename
        adb('push',str(local),shared)
        shell('cp '+shlex.quote(shared)+' '+shlex.quote(temporary+'/'+filename))
        if shell('sha256sum '+shlex.quote(temporary+'/'+filename)).decode().split()[0]!=hashlib.sha256(local.read_bytes()).hexdigest():
            raise SystemExit('Imported driver hash mismatch')
    shell('mv '+shlex.quote(temporary)+' '+shlex.quote(driver_folder))
config_path='files/imagefs/home/xuser-1/.container'
original=adb('exec-out','run-as',app,'cat',config_path);config=json.loads(original)
if config.get('graphicsDriver')!='wrapper':raise SystemExit('Container is not configured for Wrapper')
items=config['graphicsDriverConfig'].split(';');versions=[x for x in items if x.startswith('version=')]
if len(versions)!=1:raise SystemExit('Unexpected container graphics configuration')
config['graphicsDriverConfig']=';'.join('version='+name if x.startswith('version=') else x for x in items)
local=out/('container1-'+a.label+'.json');local.write_text(json.dumps(config,ensure_ascii=False,separators=(',',':'))+'\n',encoding='utf-8')
shared='/data/local/tmp/quasar-compat6/container1.json';adb('push',str(local),shared)
if adb('exec-out','run-as',app,'cat',config_path)!=original:raise SystemExit('Container edited concurrently')
backup=config_path+'.quasar-before-'+a.label+'-'+stamp;fresh=config_path+'.quasar-'+a.label+'-new'
shell('cp '+shlex.quote(config_path)+' '+shlex.quote(backup))
shell('cp '+shlex.quote(shared)+' '+shlex.quote(fresh))
if json.loads(adb('exec-out','run-as',app,'cat',fresh))!=config:raise SystemExit('Container copy differs')
shell('mv '+shlex.quote(fresh)+' '+shlex.quote(config_path))
if json.loads(adb('exec-out','run-as',app,'cat',config_path))!=config:raise SystemExit('Final container differs')
record={'status':'ZIP_COPIED_DRIVER_SELECTED','container':1,'previous_version':versions[0][8:],
    'selected_version':name,'driver_sha256':manifest['driver_sha256'],'backup':backup,'known_issues':manifest['known_issues']}
(out/'phone-installation.json').write_text(json.dumps(record,indent=2)+'\n')
print(json.dumps({'status':record['status'],'container':1,'selected_version':name,'previous_version':versions[0][8:]}))
