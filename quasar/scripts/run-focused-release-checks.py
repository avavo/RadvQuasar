"""Run bounded frontface, shared-loop and NIR checks without changing app settings."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--adb', type=Path, required=True)
p.add_argument('--serial', required=True)
p.add_argument('--driver', type=Path, required=True)
p.add_argument('--controls', type=Path, required=True)
p.add_argument('--nir-test', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
adb = [str(a.adb), '-s', a.serial]
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
def shell(command, timeout=30):
    return subprocess.check_output([*adb, 'shell', command], timeout=timeout)
def counters():
    values = {k.decode(): int(v) for k, v in re.findall(
        rb'"(GHG_S|GTO_S|GPF_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"',
        shell('cat /sys/kernel/gpu/gpu_info'))}
    if len(values) != 6: raise SystemExit('GPU fault counters unavailable')
    return values
def available():
    processes = shell('ps -A -o NAME').decode(errors='replace').splitlines()
    if any('eden_emulator' in name or name.startswith(('com.winlator', 'com.faux.vktest')) for name in processes):
        raise SystemExit('Another graphics workload is active')
available()
a.output.mkdir(parents=True, exist_ok=False)
remote = '/data/local/tmp/quasar-v045-controls'
shell('mkdir -p ' + remote)
files = [(a.driver, 'candidate.so'), (a.nir_test, 'nir-chunk-test')]
files += [(a.controls / name, name) for name in [
    'vk-shared-array-probe', 'vk-frontface-probe', 'fstri.vert.spv',
    'frontface.frag.spv', 'perf-shared-bounds.comp.spv']]
for source, name in files:
    destination = remote + '/' + name
    subprocess.run([*adb, 'push', str(source), destination], check=True, capture_output=True, timeout=30)
    if shell('sha256sum ' + shlex.quote(destination)).decode().split()[0] != sha(source):
        raise SystemExit('Transferred file differs: ' + name)
shell('chmod 700 ' + remote + '/vk-shared-array-probe ' + remote + '/vk-frontface-probe ' + remote + '/nir-chunk-test')
result = {'driver_sha256': sha(a.driver), 'scope': 'Focused changed-path controls; not full release regression',
          'games_tested': False, 'full_v044_release_gate_replayed': False,
          'thermal_stop_enabled': False, 'runs': [], 'status': 'INCOMPLETE'}
cases = [
    ('nir', 'nir-chunk-test', [], {}, b'nir_chunk_probe=PASS cases=27 gpu_work_submitted=0'),
    ('frontface-stock', 'vk-frontface-probe', ['system', remote], {}, b'frontface_probe=PASS'),
    ('frontface-candidate', 'vk-frontface-probe', [remote + '/candidate.so', remote], {}, b'frontface_probe=PASS'),
    ('shared-default', 'vk-shared-array-probe', [remote + '/candidate.so', remote], {}, b'shared_array_probe=PASS cases=40'),
    ('shared-disabled', 'vk-shared-array-probe', [remote + '/candidate.so', remote], {'QUASAR_PARTIAL_UNROLL': '0'}, b'shared_array_probe=PASS cases=40'),
]
for label, binary, arguments, options, marker in cases:
    available()
    before = counters()
    battery_before = shell('dumpsys battery').decode(errors='replace')
    env = {'MESA_SHADER_CACHE_DISABLE': 'true', 'RADV_XCLIPSE_NATIVE_ASTC': '1', **options}
    command = ['timeout', '-s', 'KILL', '25', 'env', *[k + '=' + v for k, v in env.items()], remote + '/' + binary, *arguments]
    run = subprocess.run([*adb, 'shell', shlex.join(command)], capture_output=True, timeout=35)
    log = run.stdout + run.stderr
    log_path = a.output / (label + '.log')
    log_path.write_bytes(log)
    after = counters()
    passed = run.returncode == 0 and marker in log and before == after
    result['runs'].append({'name': label, 'status': 'PASS' if passed else 'FAIL',
        'exit_code': run.returncode, 'probe_sha256': sha(dict((name, source) for source, name in files)[binary]),
        'log_sha256': sha(log_path), 'counters_before': before, 'counters_after': after,
        'battery_before': battery_before, 'environment': env})
    (a.output / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    print(label, 'PASS' if passed else 'FAIL', flush=True)
    if not passed:
        print(log.decode(errors='replace')[-4000:])
        raise SystemExit('Focused control failed: ' + label)
result['status'] = 'PASS'
(a.output / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print('focused_release_checks=PASS games_tested=false')
