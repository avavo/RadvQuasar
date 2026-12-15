"""Bundle the Android offscreen probe with the exact AD driver under test."""
import hashlib
from pathlib import Path
import zipfile

root = Path(__file__).resolve().parents[2]
probe = root / 'dist/a55-video-diagnostics-v049ad'
driver = root / 'dist/a55-ordered-v049ad/vulkan.quasar.so'
script = root / 'quasar/scripts/run-a55-video-diagnostic.sh'
readme = '''Quasar A55 video diagnostic

Extract this ZIP to Download/quasar-a55-diagnostic in Android.
In Termux, grant shared storage access with termux-setup-storage if needed.
Then run

  sh ~/storage/downloads/quasar-a55-diagnostic/run.sh

Root access through su is required. The test copies its files to a new
directory under /data/local/tmp and renders two offscreen triangles. It writes
quasar-a55-triangle-*.log in Download. Send that log for analysis.
The test does not change Android settings or thermal controls. It leaves the
temporary directory in place and does not test screen presentation.
'''
items = {'vktri': (probe / 'vktri').read_bytes(),
         'icd.so': driver.read_bytes(),
         'triangle.vert.spv': (probe / 'triangle.vert.spv').read_bytes(),
         'triangle.frag.spv': (probe / 'triangle.frag.spv').read_bytes(),
         'run.sh': script.read_bytes().replace(b'\r\n', b'\n'),
         'README.txt': readme.encode()}
package = root / 'dist/Quasar_A55_AD_VIDEO_DIAGNOSTIC.zip'
with zipfile.ZipFile(package, 'x', zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
    for name, data in items.items():
        archive.writestr('quasar-a55-diagnostic/' + name, data)
with zipfile.ZipFile(package) as archive:
    assert archive.testzip() is None
    for name, data in items.items():
        assert archive.read('quasar-a55-diagnostic/' + name) == data
print(package, hashlib.sha256(package.read_bytes()).hexdigest())
