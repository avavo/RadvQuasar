"""Validate default storage, ASTC8 override, guarded sampling and the HDR compute prototype."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import uuid

p = argparse.ArgumentParser(description=__doc__)
for arg in ['adb', 'ndk', 'driver', 'parent', 'probes', 'hdr-session', 'output']:
    p.add_argument('--' + arg, type=Path, required=True)
p.add_argument('--serial', required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
out = a.output.resolve()
out.mkdir(parents=True, exist_ok=False)
adb = [str(a.adb), '-s', a.serial]
sha = lambda b: hashlib.sha256(b).hexdigest()
remote = '/data/local/tmp/quasar-default-' + uuid.uuid4().hex[:12]

def command(args, timeout=50):
    r = subprocess.run([str(v) for v in args], cwd=root, capture_output=True, text=True, timeout=timeout)
    if r.returncode:
        raise RuntimeError(r.stdout[-1500:] + r.stderr[-1500:])
    return r.stdout

def shell(text, timeout=50):
    return command([*adb, 'shell', text], timeout)

def state():
    counters = shell('cat /sys/kernel/gpu/gpu_info')
    battery = shell('dumpsys battery')
    faults = {k: int(v) for k, v in re.findall(r'"(GHG_S|GPF_S|GTO_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"', counters)}
    assert len(faults) == 6
    return {'faults': faults, 'gpu_c': float(shell('cat /sys/kernel/gpu/gpu_tmu').split()[0]),
            'battery_percent': int(re.search(r'^\s*level:\s*(\d+)', battery, re.M)[1]),
            'battery_c': int(re.search(r'^\s*temperature:\s*(\d+)', battery, re.M)[1]) / 10}

compiler = a.ndk / 'toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
tools = {'allocation': 'vk-bc7-astc8-allocation-probe', 'cache': 'vk-cache-identity-probe',
         'marker': 'vk-buffer-marker-contract-probe', 'compute': 'vk-bc6-astc-hdr-compute'}
files = {'driver.so': a.driver, 'parent.so': a.parent,
         'inflight': a.probes / 'vk-bcn-inflight-memory-probe'}
sources = {}
for name, source in tools.items():
    path = root / 'quasar/tools' / (source + '.c')
    sources[path.relative_to(root).as_posix()] = sha(path.read_bytes().replace(b'\r\n', b'\n'))
    command([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-Imesa/include',
             path, '-ldl', '-lm', '-o', out / name])
    files[name] = out / name
files.update({n: a.hdr_session / n for n in ['encoder.spv', 'gpu-input.bin', 'gpu-expected.bin']})
assert shell('getprop ro.product.model').strip() == 'SM-S926B'
shell('mkdir ' + shlex.quote(remote))
hashes = {}
for name, path in files.items():
    command([*adb, 'push', path, remote + '/' + name])
    hashes[name] = sha(path.read_bytes())
    assert shell('sha256sum ' + shlex.quote(remote + '/' + name)).split()[0] == hashes[name]
shell('chmod 700 ' + ' '.join(remote + '/' + n for n in [*tools, 'inflight']))
initial = state()
records = []
variables = ['QUASAR_BCN_COMPRESSED', 'RADV_XCLIPSE_BC7_ALIAS', 'QUASAR_BC7_ASTC_8X8',
             'QUASAR_BC5_ASTC', 'QUASAR_BC6H_RGB9E5']
configs = {'default': {},
           'explicit-bc3': {'QUASAR_BCN_COMPRESSED': '1', 'RADV_XCLIPSE_BC7_ALIAS': '1', 'QUASAR_BC7_ASTC_8X8': '0'},
           'bc3-no-alias': {'RADV_XCLIPSE_BC7_ALIAS': '0'},
           'astc8-only': {'QUASAR_BC7_ASTC_8X8': '1'},
           'astc8-conflict': {'QUASAR_BC7_ASTC_8X8': '1', 'RADV_XCLIPSE_BC7_ALIAS': '1', 'QUASAR_BCN_COMPRESSED': '2'},
           'astc8-no-alias': {'QUASAR_BC7_ASTC_8X8': '1', 'RADV_XCLIPSE_BC7_ALIAS': '0', 'QUASAR_BCN_COMPRESSED': '2'},
           'rgba': {'QUASAR_BCN_COMPRESSED': '0', 'QUASAR_BC7_ASTC_8X8': '0'}}

def run(label, tool, args, config, driver='driver.so'):
    before = state()
    assert before['faults'] == initial['faults']
    env = ['env', *[v for k in variables for v in ['-u', k]], 'MESA_SHADER_CACHE_DISABLE=true',
           *[k + '=' + v for k, v in config.items()]]
    invocation = shlex.join([*env, 'timeout', '150', remote + '/' + tool, remote + '/' + driver, *map(str, args)])
    result = shell(invocation, 160)
    after = state()
    assert before['faults'] == after['faults']
    metrics = [line for line in result.splitlines() if line.startswith(('bcn_', 'cache_', 'INFLIGHT ', 'INFLIGHT_CYCLE ', 'BUFFERMARKER ', 'bc6_astc_hdr_compute='))]
    records.append({'name': label, 'tool': tool, 'config': config, 'driver': driver,
                    'before': before, 'after': after, 'metrics': metrics, 'output_sha256': sha(result.encode())})
    print(label + ': ' + (metrics[-1] if metrics else 'NO_METRIC'), flush=True)
    return result

allocations, identities = {}, {}
for name, config in configs.items():
    result = run(name + '-allocation', 'allocation', [], config)
    assert 'bcn_allocation_probe=PASS' in result
    allocations[name] = {f + '-' + m: int(b) for f, m, b in re.findall(r'format=(bc7s?) extent=4096x4096 levels=(\d+) bytes=(\d+)', result)}
    identities[name] = re.search(r'cache_uuid=([0-9a-f]{32})', run(name + '-cache', 'cache', [], config))[1]
assert allocations['default'] == allocations['explicit-bc3']
assert allocations['astc8-only'] == allocations['astc8-conflict'] == allocations['astc8-no-alias']
for f in ['bc7-1', 'bc7s-1']:
    assert allocations['default'][f] == 16 * 1024**2
    assert allocations['bc3-no-alias'][f] == 32 * 1024**2
    assert allocations['rgba'][f] == 80 * 1024**2
    assert allocations['astc8-only'][f] == 20 * 1024**2
parent_uuid = re.search(r'cache_uuid=([0-9a-f]{32})', run('parent-cache', 'cache', [], {}, 'parent.so'))[1]
assert parent_uuid != identities['default']
for name in ['default', 'astc8-only', 'astc8-conflict', 'rgba']:
    result = run(name + '-odd-sampling', 'inflight', [257, 6, 6, 8, 2], configs[name])
    assert 'INFLIGHT result=PASS ' in result
result = run('default-queued-sampling', 'inflight', [2048, 24, 12, 6, 2], configs['default'])
assert 'INFLIGHT result=PASS ' in result
assert 'BUFFERMARKER result=PASS' in run('marker-contract', 'marker', [], {})
result = run('hdr-r3-compute', 'compute', [remote, remote + '/gpu-input.bin',
    remote + '/gpu-expected.bin', remote + '/gpu-actual.bin'], {})
assert 'bc6_astc_hdr_compute=PASS cases=3585 wrong_bytes=0 guard_violations=0' in result
command([*adb, 'pull', remote + '/gpu-actual.bin', out / 'gpu-actual.bin'])
assert (out / 'gpu-actual.bin').read_bytes() == (a.hdr_session / 'gpu-expected.bin').read_bytes()
result = {'status': 'PASS', 'driver_sha256': hashes['driver.so'], 'file_sha256': hashes,
          'probe_sources_lf_sha256': sources, 'remote': remote, 'allocations': allocations,
          'cache_uuids': identities, 'parent_cache_uuid': parent_uuid, 'records': records,
          'cache_note': 'The existing cache fingerprints raw environment options. Equivalent storage settings can have different UUIDs.',
          'initial': initial, 'final': state(), 'device_model': 'SM-S926B',
          'raw_game_logs_collected': False, 'games_tested': False, 'device_8gb_tested': False,
          'thermal_stop_enabled': False, 'battery_stop_enabled': False,
          'native_astc_hdr_sampling_validated': False}
(out / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print('default_device_validation=PASS')
