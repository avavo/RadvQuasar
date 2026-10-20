"""Compare exact supplied driver binaries using synthetic memory lifetime controls."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import time
import uuid
import zipfile

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--output', required=True, type=Path)
p.add_argument('--adb', required=True, type=Path)
p.add_argument('--serial', required=True)
p.add_argument('--ndk', required=True, type=Path)
p.add_argument('--archive', action='append', default=[], type=Path)
p.add_argument('--driver', action='append', default=[], type=Path)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
out = a.output.resolve()
out.mkdir(parents=True, exist_ok=False)
sha = lambda data: hashlib.sha256(data).hexdigest()
adb = [str(a.adb), '-s', a.serial]


def command(args, timeout=55):
    r = subprocess.run([str(v) for v in args], capture_output=True, timeout=timeout)
    if r.returncode:
        raise RuntimeError(f'Command failed ({r.returncode}): {r.stdout.decode(errors="replace")[-2000:]} {r.stderr.decode(errors="replace")[-2000:]}')
    return r.stdout.decode(errors='replace')


def shell(text):
    return command([*adb, 'shell', text])


def state():
    mem = shell('cat /proc/meminfo')
    battery = shell('dumpsys battery')
    counters = shell('cat /sys/kernel/gpu/gpu_info')
    return {
        'memory_kib': {k: int(v) for k, v in re.findall(r'^(MemTotal|MemAvailable|CmaTotal|CmaFree|SwapFree):\s+(\d+) kB', mem, re.M)},
        'gpu_c': float(shell('cat /sys/kernel/gpu/gpu_tmu').split()[0]),
        'battery_c': int(re.search(r'^\s*temperature:\s*(\d+)', battery, re.M)[1]) / 10,
        'battery_percent': int(re.search(r'^\s*level:\s*(\d+)', battery, re.M)[1]),
        'gpu_fault_counters': {k: int(v) for k, v in re.findall(r'"(GHG_S|GPF_S|GTO_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"', counters)},
    }


drivers = []
for index, archive in enumerate(a.archive):
    with zipfile.ZipFile(archive) as z:
        meta = json.loads(z.read('meta.json'))
        library = z.read(meta['libraryName'])
    path = out / f'driver-{index}.so'
    path.write_bytes(library)
    drivers.append({'label': meta['name'], 'archive_sha256': sha(archive.read_bytes()),
                    'library_sha256': sha(library), 'library_bytes': len(library), 'local': path})
for index, path in enumerate(a.driver, len(drivers)):
    drivers.append({'label': path.parent.name, 'library_sha256': sha(path.read_bytes()),
                    'library_bytes': path.stat().st_size, 'local': path.resolve()})
assert drivers
compiler = a.ndk / 'toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
source = root / 'quasar/tools/vk-memory-lifetime-probe.c'
binary = out / 'memory-lifetime-probe'
command([compiler, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-I' + str(root / 'mesa/include'), source, '-ldl', '-lm', '-o', binary])
remote = '/data/local/tmp/quasar-stability-' + uuid.uuid4().hex[:10]
assert shell('test ! -e ' + shlex.quote(remote) + ' && echo fresh').strip() == 'fresh'
shell('mkdir ' + shlex.quote(remote))
command([*adb, 'push', binary, remote + '/probe'])
assert shell('sha256sum ' + remote + '/probe').split()[0] == sha(binary.read_bytes())
shell('chmod 700 ' + remote + '/probe')
initial = state()
records = []
for index, driver in enumerate(drivers):
    path = remote + f'/driver-{index}.so'
    command([*adb, 'push', driver['local'], path])
    assert shell('sha256sum ' + path).split()[0] == driver['library_sha256']
    before = state()
    print('Running synthetic memory lifetime:', driver['label'], flush=True)
    start = time.monotonic()
    run = subprocess.run([*adb, 'shell', 'MESA_SHADER_CACHE_DISABLE=true timeout 180 ' + shlex.join([remote + '/probe', path, remote])], capture_output=True, text=True, timeout=190)
    elapsed = time.monotonic() - start
    after = state()
    text = run.stdout + run.stderr
    m = re.search(r'^memory_lifetime_probe=(PASS|FAIL) (.*)$', text, re.M)
    values = {k: int(v) for k, v in re.findall(r'(\w+)=(\d+)', m[2])} if m else {}
    phases = [{'phase': phase, 'bytes': int(size)} for phase, size in re.findall(r'^memory_lifetime phase=(\w+) bytes=(\d+)$', text, re.M)]
    fault_stable = bool(before['gpu_fault_counters']) and before['gpu_fault_counters'] == after['gpu_fault_counters']
    passed = run.returncode == 0 and m is not None and m[1] == 'PASS' and values.get('cycles') == 12 and values.get('textures') == 48 and len(phases) == 15 and fault_stable
    record = {k: v for k, v in driver.items() if k != 'local'}
    record.update({'status': 'PASS' if passed else 'FAIL', 'exit_code': run.returncode,
                   'seconds': elapsed, 'metrics': values, 'phases': phases, 'before': before,
                   'after': after, 'gpu_fault_counters_unchanged': fault_stable,
                   'synthetic_output_sha256': sha(text.encode())})
    records.append(record)
    (out / 'results.json').write_text(json.dumps({'status': 'RUNNING', 'records': records}, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({'label': driver['label'], 'status': record['status'], 'exit_code': run.returncode, 'metrics': values}), flush=True)
    if not passed:
        break
result = {'status': 'PASS' if len(records) == len(drivers) and all(r['status'] == 'PASS' for r in records) else 'FAIL',
          'scope': 'Synthetic command upload reset and 12 cycles / 48 BC4-7 textures per driver; no game execution or crash log collection.',
          'games_tested': False, 'device_8gb_tested': False, 'game_stability_established': False,
          'raw_logs_collected': False, 'thermal_stop_enabled': False, 'battery_stop_enabled': False,
          'device_model': shell('getprop ro.product.model').strip(), 'initial': initial, 'records': records,
          'sources_sha256': {p.relative_to(root).as_posix(): sha(p.read_bytes()) for p in [source, root / 'quasar/tools/vk-image-memory-probe.c', root / 'quasar/tools/vk-scenes.c', Path(__file__)]},
          'probe_sha256': sha(binary.read_bytes())}
(out / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(json.dumps({'status': result['status'], 'drivers': len(records), 'raw_logs_collected': False}), flush=True)
raise SystemExit(0 if result['status'] == 'PASS' else 1)
