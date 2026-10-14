"""Build a staged driver experiment and run a finite probe; never install it."""
import argparse
import hashlib
import os
from pathlib import Path
import shlex
import subprocess

p = argparse.ArgumentParser()
p.add_argument('name')
p.add_argument('--mode', default='host', choices=['host', 'copy', 'copy-wait'])
p.add_argument('--skip-build', action='store_true')
p.add_argument('--draw-first', action='store_true')
args = p.parse_args()
if not args.name.replace('-', '').isalnum():
    raise SystemExit('invalid experiment name')
repo = Path(__file__).resolve().parents[2]
refs = Path('C:/Users/usuario/AppData/Local/Temp/quasar-external-refs')
build = refs / 'build-mesa263-quasar-hints-20261011'
ndk = Path('C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin')
adb = 'C:/Users/usuario/Downloads/platform-tools/adb.exe'
out = repo / 'quasar/build-occlusion-20261013'
raw = repo / 'data/devices/SM-S926B/2026-10-13-fauxvktest-throughput4/raw'
so = out / f'vulkan.{args.name}.so'
stage = 'files/quasar-lab/gpu-throughput-20261012'
env = os.environ.copy()
env['PYTHONPATH'] = 'C:/Users/usuario/AppData/Local/Temp/quasar-hints-python-20261011'
env['PATH'] = 'C:/Users/usuario/tools/glslang-16.6.0/bin;C:/Users/usuario/AppData/Local/Temp/quasar-hints-python-20261011/bin;' + env['PATH']
if not args.skip_build:
    subprocess.run(['C:/Users/usuario/AppData/Local/Temp/quasar-hints-python-20261011/bin/ninja.exe', '-C', str(build), 'src/amd/vulkan/libvulkan_radeon.so'], env=env, check=True)
    subprocess.run([str(ndk / 'llvm-strip.exe'), '-o', str(so), str(build / 'src/amd/vulkan/libvulkan_radeon.so')], check=True)
    subprocess.run([adb, 'push', str(so), f'/data/local/tmp/vulkan.{args.name}.so'], check=True, stdout=subprocess.DEVNULL)
    subprocess.run([adb, 'shell', f'run-as com.winlator.vanilla cp /data/local/tmp/vulkan.{args.name}.so {stage}/'], check=True)
print('candidate_sha256=' + hashlib.sha256(so.read_bytes()).hexdigest(), flush=True)
cmd = f'''cd {stage} &&
if ps -A -o NAME | grep -Eiq '(wineserver|GhostOfTsushima[.]exe|RE2[.]exe|RDR2[.]exe)'; then exit 2; fi
export LD_LIBRARY_PATH=/data/user/0/com.winlator.vanilla/files/imagefs/usr/lib:/system/lib64
export RADV_XCLIPSE_ADPF=0 RADV_QUASAR_QUERY_DIAG=1
{'export QUASAR_OCCLUSION_DRAW_FIRST=1' if args.draw_first else 'unset QUASAR_OCCLUSION_DRAW_FIRST'}
timeout -s KILL 25 ./vk-occlusion-probe "$PWD/vulkan.{args.name}.so" . {args.mode}'''
before = subprocess.run([adb, 'shell', 'cat /sys/kernel/gpu/gpu_info'], capture_output=True, check=True).stdout
r = subprocess.run([adb, 'shell', 'run-as com.winlator.vanilla sh -c ' + shlex.quote(cmd)], capture_output=True, timeout=35)
after = subprocess.run([adb, 'shell', 'cat /sys/kernel/gpu/gpu_info'], capture_output=True, check=True).stdout
tag = f'{args.name}-{args.mode}' + ('-draw-first' if args.draw_first else '')
(raw / f'occlusion-{tag}.log').write_bytes(r.stdout + r.stderr)
(raw / f'occlusion-{tag}.counters-before').write_bytes(before)
(raw / f'occlusion-{tag}.counters-after').write_bytes(after)
print(r.stdout.decode(errors='replace'), end='')
print(r.stderr.decode(errors='replace'), end='')
print(f'exit={r.returncode} counters_stable={before == after}')
if before != after:
    raise SystemExit('STOP: GPU fault counters changed')
raise SystemExit(r.returncode)
