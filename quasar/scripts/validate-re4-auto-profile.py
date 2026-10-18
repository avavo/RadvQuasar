from quasar_lab_device import required_adb_target, required_device_serial
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess

root = Path(__file__).resolve().parents[2]
out = root / 'artifacts/re4-auto-profile-20261018'
driver = root / 'quasar/build-r4-re4-auto-20261018/vulkan.quasar.so'
parent = root / 'quasar/build-r4-reengine-20261018/vulkan.quasar.so'
controls = root / 'quasar/build-v045-20261017/controls'
adb = ['C:/Users/usuario/Downloads/platform-tools/adb.exe', '-s', required_adb_target()]
remote = '/data/local/tmp/quasar-re4-auto-20261018'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()

def shell(command, timeout=45):
    return subprocess.check_output([*adb, 'shell', command], timeout=timeout)

if shell('getprop ro.serialno').strip() != required_device_serial().encode():
    raise SystemExit('Unexpected device')
processes = shell('ps -A -o NAME').decode().splitlines()
if any(p.lower().endswith('.exe') or 'eden_emulator' in p for p in processes):
    raise SystemExit('Game is running; do not interrupt it')
shell('mkdir -p ' + remote + '/cache')
files = [(driver, 'candidate.so'), (parent, 'parent.so'),
         (out / 'vk-re4-app-profile-probe', 'profile-probe')]
files += [(controls / n, n) for n in ['vk-frontface-probe', 'vk-shared-array-probe',
    'fstri.vert.spv', 'frontface.frag.spv', 'perf-shared-bounds.comp.spv']]
for path, name in files:
    subprocess.run([*adb, 'push', str(path), remote + '/' + name], check=True, capture_output=True)
    if shell('sha256sum ' + remote + '/' + name).decode().split()[0] != sha(path):
        raise SystemExit('Transfer mismatch: ' + name)
shell('chmod 700 ' + remote + '/profile-probe ' + remote + '/vk-frontface-probe ' + remote + '/vk-shared-array-probe')

def evidence(label):
    data = shell('dumpsys battery; dumpsys thermalservice; cat /sys/kernel/gpu/gpu_info')
    (out / (label + '-device.txt')).write_bytes(data)
    return {k.decode(): int(v) for k, v in re.findall(
        rb'"(GHG_S|GTO_S|GPF_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"', data)}

before = evidence('before')
result = {'driver_sha256': sha(driver), 'status': 'INCOMPLETE',
    'scope': 'RE4 automatic cache policy and focused native Vulkan controls',
    'games_tested': False, 'thermal_stop_enabled': False, 'runs': []}
base = ['env', '-u', 'MESA_SHADER_CACHE_MAX_SIZE', '-u', 'MESA_GLSL_CACHE_MAX_SIZE',
    'MESA_SHADER_CACHE_DIR=' + remote + '/cache']
cases = [
    ('windows', r'C:\Games\RE4\re4.exe', '2G', []),
    ('case-spaces', r'F:\Games emuladores\RE4.EXE', '2G', []),
    ('unix', '/home/xuser/.wine/drive_c/RE4/re4.exe', '2G', []),
    ('bare', 're4.exe', '2G', []),
    ('neighbor', r'C:\Games\re4.exe.bak', '<unset>', []),
    ('other-game', r'C:\Games\re2.exe', '<unset>', []),
    ('directory', '/games/re4.exe/other.exe', '<unset>', []),
    ('override', 're4.exe', '512M', ['MESA_SHADER_CACHE_MAX_SIZE=512M']),
    ('explicit-empty', 're4.exe', '', ['MESA_SHADER_CACHE_MAX_SIZE=']),
    ('legacy-override', 're4.exe', '<unset>', ['MESA_GLSL_CACHE_MAX_SIZE=128M']),
]
uuids = []
for label, argv0, expected, env in cases:
    command = [*base, *env, remote + '/profile-probe', '--exec', argv0, remote + '/candidate.so', expected]
    run = subprocess.run([*adb, 'shell', shlex.join(command)], capture_output=True, timeout=45)
    log = run.stdout + run.stderr
    (out / (label + '.log')).write_bytes(log)
    passed = run.returncode == 0 and b'app_profile_probe=PASS' in log
    result['runs'].append({'name': label, 'passed': passed, 'exit_code': run.returncode,
                          'argv0': argv0, 'expected_cache': expected, 'environment': env})
    if not passed:
        print(log.decode(errors='replace'))
        raise SystemExit('Failed: ' + label)
    uuids.append(re.search(rb'uuid=([a-f0-9]{32})', log)[1].decode())
    print(label, 'PASS', flush=True)

run = subprocess.run([*adb, 'shell', shlex.join([*base, remote + '/profile-probe', '--exec',
    r'C:\Games\RE4\re4.exe', remote + '/parent.so', '<unset>'])], capture_output=True, timeout=45)
log = run.stdout + run.stderr
(out / 'parent.log').write_bytes(log)
if run.returncode or b'app_profile_probe=PASS' not in log:
    raise SystemExit('Parent control failed: ' + log.decode(errors='replace'))
parent_uuid = re.search(rb'uuid=([a-f0-9]{32})', log)[1].decode()
if set(uuids) != {parent_uuid}:
    raise SystemExit('Unexpected shader cache UUID change')
result['pipeline_cache_uuid'] = parent_uuid
result['parent_cache_uuid_preserved'] = True

for label, binary, marker in [
    ('frontface', 'vk-frontface-probe', b'frontface_probe=PASS'),
    ('shared-array', 'vk-shared-array-probe', b'shared_array_probe=PASS cases=40'),
]:
    command = [*base, 'MESA_SHADER_CACHE_DISABLE=true', remote + '/' + binary, remote + '/candidate.so', remote]
    run = subprocess.run([*adb, 'shell', shlex.join(command)], capture_output=True, timeout=45)
    log = run.stdout + run.stderr
    (out / (label + '.log')).write_bytes(log)
    passed = run.returncode == 0 and marker in log
    result['runs'].append({'name': label, 'passed': passed, 'exit_code': run.returncode})
    if not passed:
        raise SystemExit('Failed ' + label + ': ' + log.decode(errors='replace'))
    print(label, 'PASS', flush=True)

after = evidence('after')
result['fault_counters_before'] = before
result['fault_counters_after'] = after
if not before or before != after:
    raise SystemExit('GPU counter delta or counters unavailable')
result['status'] = 'PASS'
(out / 'validation.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print('re4_auto_profile=PASS games_tested=false')
