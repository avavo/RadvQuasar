"""Validate BC7 option precedence using structured synthetic results, without game logs."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import time
import uuid

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--output', required=True, type=Path)
p.add_argument('--candidate', required=True, type=Path)
p.add_argument('--parent', required=True, type=Path)
p.add_argument('--adb', required=True, type=Path)
p.add_argument('--serial', required=True)
p.add_argument('--ndk', required=True, type=Path)
p.add_argument('--glslang', required=True, type=Path)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
out = a.output.resolve()
out.mkdir(parents=True, exist_ok=False)
sha = lambda data: hashlib.sha256(data).hexdigest()
adb = [str(a.adb), '-s', a.serial]
remote = '/data/local/tmp/quasar-bc7-preference-' + uuid.uuid4().hex[:10]


def command(args, timeout=55):
    r = subprocess.run([str(v) for v in args], capture_output=True, timeout=timeout)
    if r.returncode:
        raise RuntimeError(r.stdout.decode(errors='replace')[-1500:] + r.stderr.decode(errors='replace')[-1500:])
    return r.stdout.decode(errors='replace')


def shell(text):
    return command([*adb, 'shell', text])


def state():
    text = shell('cat /sys/kernel/gpu/gpu_info')
    battery = shell('dumpsys battery')
    faults = {k: int(v) for k, v in re.findall(r'"(GHG_S|GPF_S|GTO_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"', text)}
    assert len(faults) == 6
    return {'gpu_c': float(shell('cat /sys/kernel/gpu/gpu_tmu').split()[0]), 'gpu_fault_counters': faults,
            'battery_c': int(re.search(r'^\s*temperature:\s*(\d+)', battery, re.M)[1]) / 10,
            'battery_percent': int(re.search(r'^\s*level:\s*(\d+)', battery, re.M)[1])}


compiler = a.ndk / 'toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
for name in ['vk-bcn-allocation-probe', 'vk-cache-identity-probe', 'vk-memory-lifetime-probe',
             'vk-texture-stream-stability', 'vk-bcn-pattern-probe']:
    defines = ['HAVE_PTHREAD', 'HAVE_STRUCT_TIMESPEC', 'HAVE_ENDIAN_H', 'HAVE___BUILTIN_CLZ',
               'HAVE___BUILTIN_CLZLL', 'HAVE___BUILTIN_CTZ', 'HAVE___BUILTIN_UNREACHABLE']
    command([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
             *['-D' + d for d in defines], '-I' + str(root / 'mesa/include'), '-I' + str(root / 'mesa/src'),
             root / 'quasar/tools' / (name + '.c'), '-ldl', '-lm', '-o', out / name])
for name in ['fstri.vert', 'tex.frag', 'tex-material.frag', 'bcn-state.comp', 'bcn-array.frag', 'bcn-volume.frag']:
    command([a.glslang, '--target-env', 'vulkan1.1', '-V', root / 'quasar/tests/graphics/scenes' / name,
             '-o', out / (name + '.spv')])
assert shell('test ! -e ' + remote + ' && echo fresh').strip() == 'fresh'
shell('mkdir ' + remote)
files = {path.name: path for path in out.iterdir() if path.is_file()}
files.update({'candidate.so': a.candidate.resolve(), 'parent.so': a.parent.resolve()})
for name, path in files.items():
    command([*adb, 'push', path, remote + '/' + name])
    assert shell('sha256sum ' + remote + '/' + name).split()[0] == sha(path.read_bytes()), name
shell('chmod 700 ' + ' '.join(remote + '/' + name for name in files if name.startswith('vk-')))
base = {'MESA_SHADER_CACHE_DISABLE': 'true', 'QUASAR_BCN_COMPRESSED': '1', 'QUASAR_BC5_ASTC': '1',
        'QUASAR_BC5_ASTC_3D': '1', 'QUASAR_BC6H_RGB9E5': '0', 'RADV_XCLIPSE_BC7_ALIAS': '0',
        'QUASAR_BC7_ASTC_8X8': '0', 'RADV_XCLIPSE_BCSNORM_EXACT': '0', 'RADV_XCLIPSE_BC7SRGB_RGBA8': '0'}
conflict = {'QUASAR_BCN_COMPRESSED': '2', 'RADV_XCLIPSE_BC7_ALIAS': '1', 'QUASAR_BC7_ASTC_8X8': '1'}
alias_control = {**conflict, 'QUASAR_BC7_ASTC_8X8': '0'}
astc_only = {**conflict, 'RADV_XCLIPSE_BC7_ALIAS': '0'}
records = []
initial = state()


def run(name, probe, driver, args=(), options=None, expected_exit=(0,)):
    before = state()
    environment = {**base, **(options or {})}
    cmd = ' '.join(k + '=' + shlex.quote(v) for k, v in environment.items())
    cmd += ' timeout 180 ' + shlex.join([remote + '/' + probe, remote + '/' + driver + '.so', *args])
    start = time.monotonic()
    result = subprocess.run([*adb, 'shell', cmd], capture_output=True, text=True, timeout=190)
    text = result.stdout + result.stderr
    after = state()
    assert result.returncode in expected_exit, (name, result.returncode, text[-2000:])
    assert before['gpu_fault_counters'] == after['gpu_fault_counters'], 'GPU fault delta: ' + name
    record = {'name': name, 'driver': driver, 'environment': environment, 'exit_code': result.returncode,
              'seconds': time.monotonic() - start, 'before': before, 'after': after,
              'synthetic_output_sha256': sha(text.encode())}
    records.append(record)
    print(name, 'completed', flush=True)
    return record, text


allocations, caches = {}, {}
for label, opts in [('default', {}), ('conflict', conflict), ('alias-control', alias_control), ('astc-only', astc_only)]:
    for driver in ['parent', 'candidate']:
        rec, text = run(label + '-allocation-' + driver, 'vk-bcn-allocation-probe', driver, options=opts)
        rows = [{'format': f, 'levels': int(l), 'bytes': int(b)} for f, l, b in re.findall(
            r'bcn_allocation=PASS format=(\w+) size=4096x4096 levels=(\d+) bytes=(\d+)', text)]
        assert len(rows) == 22
        rec['allocation'] = rows
        allocations[label, driver] = rows
        rec, text = run(label + '-cache-' + driver, 'vk-cache-identity-probe', driver, options=opts)
        cache = re.search(r'^cache_uuid=([0-9a-f]{32})$', text, re.M)[1]
        rec['cache_uuid'] = cache
        caches[label, driver] = cache
for label in ['default', 'alias-control', 'astc-only']:
    assert allocations[label, 'candidate'] == allocations[label, 'parent']
    assert caches[label, 'candidate'] == caches[label, 'parent']
assert allocations['conflict', 'candidate'] == allocations['alias-control', 'parent']
assert caches['conflict', 'candidate'] != caches['conflict', 'parent']

pairs = []
cases = [('default', 'bc4', 'tight'), ('default', 'bc5', 'tight'), ('default', 'bc6u', 'float'),
         ('default', 'bc7', 'tight')]
cases += [('conflict', fmt, variant) for fmt, variant in [
    ('bc7', 'tight'), ('bc7s', 'tight'), ('bc7', 'mipbatch'), ('bc7', 'array'), ('bc7', 'volume'),
    ('bc7', 'blockcopy'), ('bc7', 'subblocks'), ('bc7', 'multiregion'), ('bc7', 'viewalias'), ('bc7', 'alpha-test')]]
cases += [('astc-only', 'bc7', variant) for variant in ['tight', 'subblocks', 'mipbatch']]
for index, (label, fmt, variant) in enumerate(cases):
    payloads = []
    for driver in ['parent', 'candidate']:
        directory = remote + f'/pattern-{index}-{driver}'
        shell('mkdir ' + directory)
        opts = {} if label == 'default' else astc_only if label == 'astc-only' else alias_control if driver == 'parent' else conflict
        opts = {**opts, 'TMPDIR': directory}
        rec, text = run(f'{label}-{fmt}-{variant}-{driver}', 'vk-bcn-pattern-probe', driver,
                        [remote, fmt, variant, 'core'], opts, (0, 1))
        line = re.search(r'^bcn_pattern=(PASS|FAIL) .*$', text, re.M)
        assert line and 'guard_violations=0 ' in line[0] and 'bcn_queries=PASS ' in text, text[-2000:]
        assert (rec['exit_code'] == 0) == (line[1] == 'PASS')
        width, height = map(int, re.search(r' size=(\d+)x(\d+) ', line[0]).groups())
        payload = subprocess.check_output([*adb, 'exec-out', 'cat', directory + '/' + fmt + '-' + variant + '.rgba'], timeout=30)
        assert len(payload) == width * height * (16 if variant == 'float' else 4)
        rec['pattern_result'] = line[0]
        rec['sampled_pixels_sha256'] = sha(payload)
        payloads.append(payload)
    assert payloads[0] == payloads[1], (label, fmt, variant)
    pairs.append({'label': label, 'format': fmt, 'variant': variant, 'pixels_equal': True})

for driver, opts in [('parent', alias_control), ('candidate', conflict)]:
    rec, text = run('lifetime-' + driver, 'vk-memory-lifetime-probe', driver, [remote], opts)
    line = re.search(r'^memory_lifetime_probe=PASS (.*)$', text, re.M)
    assert line
    rec['metrics'] = {k: int(v) for k, v in re.findall(r'(\w+)=(\d+)', line[1])}
    assert rec['metrics']['cycles'] == 12 and rec['metrics']['textures'] == 48
    rec, text = run('stream-' + driver, 'vk-texture-stream-stability', driver, [remote, '2048', '8'], opts)
    line = re.search(r'^texture_stream=PASS (.*)$', text, re.M)
    assert line
    rec['metrics'] = {k: int(v) for k, v in re.findall(r'(\w+)=(\d+)', line[1])}
    assert rec['metrics']['rounds'] == 8 and rec['metrics']['textures'] == 48 and rec['metrics']['mip_uploads'] == 288

result = {'status': 'PASS', 'validation_scope': 'Synthetic format allocation, option cache identity, bytewise paired sampled pixels and bounded upload cycles.',
          'candidate_sha256': sha(a.candidate.read_bytes()), 'parent_sha256': sha(a.parent.read_bytes()),
          'games_tested': False, 'game_crash_fix_established': False, 'device_8gb_tested': False,
          'raw_logs_collected': False, 'thermal_stop_enabled': False, 'battery_stop_enabled': False,
          'pixel_pairs': pairs, 'records': records, 'initial': initial, 'final': state(),
          'file_sha256': {n: sha(p.read_bytes()) for n, p in files.items()},
          'runner_sha256': sha(Path(__file__).read_bytes())}
(out / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(json.dumps({'status': 'PASS', 'pixel_pairs': len(pairs), 'processes': len(records), 'raw_logs_collected': False}), flush=True)
