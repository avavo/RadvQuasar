"""Verify the v0.3.3 source, binary and native gralloc evidence, then package it."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('source', type=Path)
p.add_argument('build', type=Path)
p.add_argument('driver', type=Path)
p.add_argument('output', type=Path)
p.add_argument('--llvm-bin', type=Path, required=True)
p.add_argument('--replace-generated', action='store_true')
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
profile_path = root / 'quasar/radv-integration/magellan-quasar4-swapchain-usage/profile.json'
profile = json.loads(profile_path.read_text(encoding='utf-8'))
sha = lambda data: hashlib.sha256(data).hexdigest()
driver_sha = sha(a.driver.read_bytes())
if driver_sha != profile['device_validation']['driver_sha256']:
    raise ValueError('Driver differs from the tested binary')
if set(profile['series']) != set(profile['patch_sha256']):
    raise ValueError('Every patch must be pinned')
for name, expected in profile['patch_sha256'].items():
    if sha((profile_path.parent / name).read_bytes()) != expected:
        raise ValueError('Patch changed: ' + name)
for name, expected in profile['external_quasar_inputs'].items():
    if sha((root / name).read_bytes()) != expected:
        raise ValueError('External build input changed: ' + name)
for name, expected in profile['files_lf_sha256'].items():
    source = a.source / name
    actual = sha(source.read_bytes().replace(b'\r\n', b'\n')) if source.exists() else None
    if actual != expected:
        raise ValueError('Prepared source changed: ' + name)
with tempfile.TemporaryDirectory(prefix='quasar-swapchain-strip-') as temp:
    stripped = Path(temp) / 'driver.so'
    subprocess.run([str(a.llvm_bin / 'llvm-strip.exe'), '--strip-unneeded', '-o', str(stripped),
                    str(a.build / 'src/amd/vulkan/libvulkan_radeon.so')], check=True)
    if stripped.read_bytes() != a.driver.read_bytes():
        raise ValueError('Built and tested libraries differ')
header = subprocess.check_output([str(a.llvm_bin / 'llvm-readelf.exe'), '-h', str(a.driver)], text=True)
if not re.search(r'Machine:\s+AArch64', header) or not re.search(r'Type:\s+DYN', header):
    raise ValueError('Expected an AArch64 shared library')

evidence = root / 'data/devices/SM-S926B/2026-10-15-swapchain-usage'
native = json.loads((evidence / 'public/native-results.json').read_text(encoding='utf-8'))
for row in native['records']:
    path = evidence / 'raw' / (row['name'] + '.json')
    raw = json.loads(path.read_text(encoding='utf-8'))
    log = path.with_suffix('.log').read_bytes()
    if sha(path.read_bytes()) != row['original_record_sha256'] or sha(log) != row['original_log_sha256']:
        raise ValueError('Evidence changed: ' + row['name'])
    if not raw['counters_stable'] or raw['driver_sha256'] != row['driver_sha256']:
        raise ValueError('Evidence identity mismatch')
rows = {row['name']: row for row in native['records']}
for name in ['v032-1440x3120-lineardefault', 'v033-1440x3120-linear0']:
    row = rows[name]
    if row['exit_code'] != 1 or not any('= -1000158000 ' in line for line in row['observed']):
        raise ValueError('The swapchain control did not reproduce the reported error')
for name in ['v033-1440x3120-lineardefault', 'v033-64x64-lineardefault']:
    row = rows[name]
    if row['exit_code'] or row['driver_sha256'] != driver_sha:
        raise ValueError('GPU-only swapchain correction failed')
    frames = [line for line in row['observed'] if line.startswith('gpu_only_frame=')]
    if len(frames) != 8 or not all('wrong=0 consumer=PASS' in line for line in frames):
        raise ValueError('Missing successful frame/readback/consumer checks')
    if not any(line.startswith('ahb_query protected=1 ') and line.endswith('cpu_bits=0x0') for line in row['observed']):
        raise ValueError('Protected image query acquired CPU usage')

if a.output.exists():
    previous = json.loads((a.output / 'package-validation.json').read_text(encoding='utf-8'))
    if not a.replace_generated or previous['version'] != 'v0.3.3' or previous['driver_sha256'] != driver_sha:
        raise ValueError('Use a fresh output or explicitly replace this same generated package')
a.output.mkdir(parents=True, exist_ok=a.replace_generated)
baseline = root / 'packages/quasar940-adrenotools/quasar4-owned-residual-20261014'
meta = json.loads((baseline / 'meta.json').read_text(encoding='utf-8'))
pvrtc = meta['description'].partition('\n\nPVRTC1 decoder/reference attribution:')[2]
meta.update(name='Quasar-v0.3.3-swapchain', packageVersion='Quasar-v0.3.3-swapchain-20261015',
            description='Xclipse 940. Completes Samsung linear allocation policy in VkAndroidHardwareBufferUsageANDROID, used by the Android loader for GPU-only swapchains. Protected images and depth/stencil attachments exclude added CPU usage. Default 1440x3120 sRGB BufferQueue swapchain, eight render-pass-clear frames, readback before present and consumer acquisition passed. v0.3.2 and disabled-workaround controls reproduce VK_ERROR_INVALID_DRM_FORMAT_MODIFIER_PLANE_LAYOUT_EXT. FauxVkTest user validation remains pending. Mesa/BCn migration is deferred. Based on JimVulkan/radv-xclipse, MIT.\n\nPVRTC1 decoder/reference attribution:' + pvrtc)
meta_blob = (json.dumps(meta, indent=2, ensure_ascii=False) + '\n').encode('utf-8')
notices = [(root / 'LICENSE').read_bytes(), (root / 'NOTICE.md').read_bytes(),
           (a.source / 'docs/license.rst').read_bytes(),
           b'Samsung linear allocation workaround: Copyright 2026 JimVulkan; Copyright 2026 Quasar; MIT.\n',
           ('PVRTC1 attribution:' + pvrtc).encode('utf-8')]
license_files = {}
for directory in [a.source / 'licenses', a.source / 'subprojects/libdrm-2.4.133',
                  a.source / 'subprojects/expat-2.5.0', a.source / 'subprojects/zlib-1.3.1']:
    for path in directory.glob('*'):
        if path.is_file() and (directory.name == 'licenses' or path.name.lower().startswith(('copying', 'license'))):
            name = 'licenses/' + directory.name + '/' + path.name
            license_files[name] = path.read_bytes()
            notices.extend([name.encode('utf-8'), path.read_bytes()])
notice_blob = b'\n\n'.join(notices)

def archive(path, entries):
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, data in sorted(entries.items()):
            item = zipfile.ZipInfo(name, date_time=(2026, 10, 15, 0, 0, 0))
            item.compress_type = zipfile.ZIP_DEFLATED
            item.external_attr = 0o644 << 16
            z.writestr(item, data)
    with zipfile.ZipFile(path) as z:
        if z.testzip() is not None:
            raise ValueError('ZIP verification failed')

driver_zip = a.output / 'Quasar-v0.3.3-swapchain.zip'
archive(driver_zip, {'meta.json': meta_blob, 'vulkan.quasar.so': a.driver.read_bytes(),
                     'THIRD_PARTY_NOTICES.txt': notice_blob})
entries = {'profile.json': profile_path.read_bytes(), 'THIRD_PARTY_NOTICES.txt': notice_blob,
           'evidence/native-results.json': (evidence / 'public/native-results.json').read_bytes(),
           'evidence/source-delta.json': (evidence / 'public/source-delta.json').read_bytes(), **license_files}
for name in profile['series']:
    path = (profile_path.parent / name).resolve()
    entries['repository/' + path.relative_to(root).as_posix()] = path.read_bytes()
for name in profile['external_quasar_inputs']:
    entries['repository/' + name] = (root / name).read_bytes()
for name, digest in profile['files_lf_sha256'].items():
    if digest is not None:
        entries['prepared-mesa/' + name] = (a.source / name).read_bytes().replace(b'\r\n', b'\n')
for name in ['quasar/scripts/package-swapchain-usage.py', 'quasar/scripts/build-radv-android.ps1',
             'quasar/tools/vk-gpu-only-swapchain-probe.c', 'quasar/tools/vk-image-memory-probe.c',
             'quasar/tools/vk-scenes.c', 'quasar/tools/vk-async-upload.inc',
             'quasar/radv-integration/magellan-quasar4-swapchain-usage/README.md']:
    entries['repository/' + name] = (root / name).read_bytes()
source_zip = a.output / 'Quasar-v0.3.3-swapchain-source-evidence.zip'
archive(source_zip, entries)
for name, data in [('meta.json', meta_blob), ('THIRD_PARTY_NOTICES.txt', notice_blob),
                   ('profile.json', profile_path.read_bytes())]:
    (a.output / name).write_bytes(data)
shutil.copyfile(a.driver, a.output / 'vulkan.quasar.so')
result = {'status': 'GPU_ONLY_SWAPCHAIN_PASS_FAUX_PENDING', 'version': 'v0.3.3',
          'driver_sha256': driver_sha, 'driver_bytes': a.driver.stat().st_size,
          'source_profile_sha256': sha(profile_path.read_bytes()),
          'adrenotools_zip_sha256': sha(driver_zip.read_bytes()),
          'source_evidence_zip_sha256': sha(source_zip.read_bytes()),
          'source_files_verified': len(profile['files_lf_sha256']),
          'external_inputs_verified': len(profile['external_quasar_inputs']),
          'patches_verified': len(profile['series']), 'rebuilt_equals_tested_binary': True,
          'native_tests': 'GPU-only swapchain PASS, eight frames per size; v0.3.2 and disabled controls reproduced error',
          'fauxvktest': 'PENDING_USER_TEST', 'physical_scanout_tested': False,
          'game_tested': False, 'cts_tested': False, 'delivery': 'LOCAL_ONLY'}
(a.output / 'package-validation.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(json.dumps(result, indent=2))
