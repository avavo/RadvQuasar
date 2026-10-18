import hashlib
import json
from pathlib import Path
import urllib.request
import zipfile

root=Path(__file__).resolve().parents[2]
folder=root/'quasar/build-bcn-storage-prototype-20261017/arm-oracle'
folder.mkdir(parents=True,exist_ok=True)
url='https://github.com/ARM-software/astc-encoder/releases/download/5.7.0/astcenc-5.7.0-windows-x64.zip'
expected='cbde7c78adcc90d0d90ecf10f32d03f3340fbe1720cb6d6c892147d625e74d2d'
archive=folder/'astcenc-5.7.0-windows-x64.zip'
if not archive.exists(): urllib.request.urlretrieve(url,archive)
if hashlib.sha256(archive.read_bytes()).hexdigest()!=expected: raise RuntimeError('Official archive digest differs')
files={}
with zipfile.ZipFile(archive) as z:
    for item in z.infolist():
        name=Path(item.filename).name
        if name.lower().endswith('sse2.exe') or 'license' in name.lower() or name.lower().endswith('.dll'):
            data=z.read(item);(folder/name).write_bytes(data)
            files[name]=hashlib.sha256(data).hexdigest()
record={'url':url,'version':'5.7.0','archive_sha256':expected,'digest_source':'Official GitHub release asset digest', 'files':files}
(folder/'provenance.json').write_text(json.dumps(record,indent=2)+'\n')
print(json.dumps(record,indent=2))
