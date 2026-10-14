"""Compile the Compat 7 capability query and optional-state rendering probe."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p = argparse.ArgumentParser()
p.add_argument('source', type=Path)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
out = root / 'quasar/build-compat7-20261013'
out.mkdir(parents=True, exist_ok=True)
clang = 'C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
glslang = 'C:/Users/usuario/tools/glslang-16.6.0/bin/glslangValidator.exe'
targets = {'compatibility-audit': 'vk-compatibility-audit-probe.c',
           'optional-raster-probe': 'vk-optional-raster-probe.c'}
for name, source in targets.items():
    subprocess.run([clang, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-I' + str(a.source / 'include'), '-I' + str(a.source / 'include/android_stub'),
                    str(root / 'quasar/tools' / source), '-ldl', '-lm', '-landroid', '-lmediandk',
                    '-o', str(out / name)], check=True)
scene = root / 'quasar/tests/graphics/scenes/optional-stream0.geom'
subprocess.run([glslang, '-V', '--target-env', 'vulkan1.3', '--spirv-val', str(scene),
                '-o', str(out / (scene.name + '.spv'))], check=True)
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
sources = [root / 'quasar/tools' / name for name in targets.values()]
sources += [root / 'quasar/tools/vk-image-memory-probe.c', scene]
artifacts = [out / name for name in targets] + [out / (scene.name + '.spv')]
manifest = {'status': 'COMPILED_SPIRV_VALIDATED', 'gpu_execution_evidence_is_separate': True,
            'sources_sha256': {str(path.relative_to(root)): sha(path) for path in sources},
            'artifacts_sha256': {path.name: sha(path) for path in artifacts}}
(out / 'prepared-probes.json').write_text(json.dumps(manifest, indent=2) + '\n')
print('compat7_probe_build=PASS native_probes=2')
