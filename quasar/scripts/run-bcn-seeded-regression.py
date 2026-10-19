"""Run reproducible BCn uploads against the independent Mesa CPU oracle.

The target must be a debuggable Android laboratory app. This script neither
launches nor modifies that app. Driver and probe artifacts are copied into a
separate lab directory, and every transferred artifact is verified by SHA-256.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import time


def digest(data):
    return hashlib.sha256(data).hexdigest()


def fixtures(output):
    formats = ['bc4', 'bc4sn', 'bc5', 'bc5sn', 'bc6u', 'bc6s', 'bc7', 'bc7s']
    cases = []
    folder = output / 'fixtures'
    folder.mkdir(exist_ok=True)
    for fmt in formats:
        configs = [('tight', w, h, 1, 1) for w, h in
                   [(1, 1), (2, 3), (3, 5), (4, 4), (5, 7), (7, 9), (15, 17),
                    (31, 33), (63, 65), (127, 129), (257, 129), (512, 257), (1023, 511)]]
        configs += [('padded', 65, 33, 1, 1), ('unaligned', 129, 65, 1, 1),
                    ('imagecopy', 31, 33, 1, 1), ('blockcopy', 64, 128, 1, 1),
                    ('mip', 63, 65, 5, 1), ('mipbatch', 257, 129, 6, 1),
                    ('array', 33, 17, 3, 5), ('array', 7, 9, 1, 7),
                    ('volume', 9, 17, 1, 5)]
        if fmt not in ['bc6u', 'bc6s']:
            configs += [('swizzle', 17, 9, 1, 1)]
        if fmt in ['bc4sn', 'bc5sn', 'bc6u', 'bc6s']:
            configs += [('float', 13, 11, 1, 1)]
        for config_index, (scene, w, h, levels, layers) in enumerate(configs):
            for trial in range(3):
                seed = (0x94041000 ^ (formats.index(fmt) << 24) ^ (config_index << 8) ^ trial) & 0xffffffff
                state = seed
                data = bytearray()
                block_bytes = 8 if fmt in ['bc4', 'bc4sn'] else 16
                blocks = sum(((w >> level) + 3) // 4 * (((h >> level) + 3) // 4) * layers
                             for level in range(levels))
                for block in range(blocks):
                    payload = bytearray()
                    for word in range(block_bytes // 4):
                        state ^= (state << 13) & 0xffffffff
                        state ^= state >> 17
                        state ^= (state << 5) & 0xffffffff
                        payload.extend(state.to_bytes(4, 'little'))
                    if fmt in ['bc7', 'bc7s']:
                        mode = block % 8
                        payload[0] = (payload[0] & (255 << (mode + 1))) | (1 << mode)
                    if fmt in ['bc6u', 'bc6s']:
                        legal = [0, 1, 2, 6, 10, 14, 18, 22, 26, 30, 3, 7, 11, 15]
                        mode = legal[block % len(legal)]
                        mask = 3 if mode < 2 else 31
                        payload[0] = (payload[0] & ~mask) | mode
                    data.extend(payload)
                name = f'{len(cases):04d}-{fmt}-{scene}-{trial}'
                path = folder / (name + '.blocks')
                path.write_bytes(data)
                cases.append({'name': name, 'format': fmt, 'scene': scene, 'width': w, 'height': h,
                              'levels': levels, 'layers': layers, 'selected_mip': trial % levels,
                              'selected_slice': (trial * 3) % layers, 'seed': seed, 'blocks': blocks,
                              'input_file': path.name, 'input_sha256': digest(data), 'input_bytes': len(data),
                              'api': ['core', 'legacy', 'khr'][trial]})
    return cases


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--adb', required=True)
    parser.add_argument('--app', default='com.winlator.vanilla')
    parser.add_argument('--probe-directory', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    parser.add_argument('--driver', action='append', required=True, help='label=local shared object')
    parser.add_argument('--env', action='append', default=[],
                        help='extra KEY=VALUE for every probe run, e.g. QUASAR_BC5_ASTC=0 for exact BC5')
    parser.add_argument('--batch-size', type=int, default=8, choices=range(1, 17))
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)

    def adb(*items, **kw):
        return subprocess.run([args.adb, *items], check=True, capture_output=True, timeout=90, **kw).stdout

    def shell(script, timeout=180):
        return subprocess.run([args.adb, 'shell', '-T', 'run-as', args.app, 'sh'],
                              input=script.encode(), capture_output=True, timeout=timeout)

    def battery():
        text = adb('shell', 'dumpsys', 'battery').decode()
        match = re.search(r'^\s*temperature:\s*(\d+)', text, re.M)
        if not match:
            raise RuntimeError('Battery temperature unavailable')
        return int(match[1]) / 10

    def faux_active():
        check = subprocess.run([args.adb, 'shell', 'pidof', 'com.faux.vktest:run'],
                               capture_output=True, timeout=15)
        if check.returncode not in [0, 1]:
            raise RuntimeError('Cannot inspect concurrent benchmark state')
        return bool(check.stdout.strip())

    cases = fixtures(output)
    drivers = []
    for item in args.driver:
        label, name = item.split('=', 1)
        if not re.fullmatch(r'[a-zA-Z0-9_-]+', label):
            raise ValueError('Invalid driver label')
        path = Path(name).resolve()
        drivers.append({'label': label, 'sha256': digest(path.read_bytes()), 'bytes': path.stat().st_size,
                        'local': path})
    probe_files = [args.probe_directory / name for name in ['vk-bcn-pattern-probe', 'fstri.vert.spv',
                   'tex.frag.spv', 'tex-material.frag.spv', 'bcn-state.comp.spv',
                   'bcn-array.frag.spv', 'bcn-volume.frag.spv']]
    artifacts = {p.name: digest(p.read_bytes()) for p in probe_files}
    identity = digest(json.dumps({'cases': cases, 'probe': artifacts}, sort_keys=True).encode())
    stage = 'files/quasar-lab/seeded-bcn-' + identity[:12]
    base = '/data/user/0/' + args.app + '/' + stage
    remote_temp = '/data/local/tmp/quasar-seeded-' + identity[:12]
    adb('shell', 'mkdir', '-p', remote_temp)
    adb('push', str(output / 'fixtures') + '/.', remote_temp + '/fixtures/')
    adb('shell', 'run-as', args.app, 'mkdir', '-p', stage + '/fixtures')
    copied = shell('cp -R ' + shlex.quote(remote_temp + '/fixtures/.') + ' ' + shlex.quote(base + '/fixtures/') + '\n')
    copied.check_returncode()

    def stage_file(path, name):
        adb('push', str(path), remote_temp + '/' + name)
        adb('shell', 'run-as', args.app, 'cp', remote_temp + '/' + name, stage + '/' + name)
        actual = adb('shell', 'run-as', args.app, 'sha256sum', stage + '/' + name).decode().split()[0]
        if actual != digest(path.read_bytes()):
            raise RuntimeError('Artifact transfer mismatch: ' + name)

    for path in probe_files:
        stage_file(path, path.name)
    adb('shell', 'run-as', args.app, 'chmod', '700', stage + '/vk-bcn-pattern-probe')
    for driver in drivers:
        stage_file(driver['local'], driver['label'] + '.so')
    verification = shell('cd ' + shlex.quote(base) + '\nsha256sum fixtures/*.blocks\n')
    verification.check_returncode()
    got = {Path(line.split(maxsplit=1)[1]).name: line.split()[0]
           for line in verification.stdout.decode().splitlines()}
    if got != {case['input_file']: case['input_sha256'] for case in cases}:
        raise RuntimeError('Fixture transfer mismatch')
    manifest = {'identity_sha256': identity, 'generator': 'xorshift32, legal BPTC modes cycled per fixture',
                'cases_per_driver': len(cases), 'cases': cases, 'artifacts': artifacts,
                'drivers': [{k: v for k, v in d.items() if k != 'local'} for d in drivers],
                'temperature_pause': False, 'extra_environment': args.env, 'faux_operated': False,
                'oracle': 'Mesa CPU BCn decode; original probe thresholds unchanged',
                'guards': '256 bytes before and after each pixel readback',
                'game_tested': False, 'physical_scanout_tested': False}
    manifest_file = output / 'manifest.json'
    if manifest_file.exists() and json.loads(manifest_file.read_bytes()) != manifest:
        raise RuntimeError('Output directory belongs to another experiment')
    manifest_file.write_text(json.dumps(manifest, indent=2) + '\n')
    pending = []
    for index, case in enumerate(cases):
        order = drivers if index % 2 == 0 else list(reversed(drivers))
        for driver in order:
            label = case['name'] + '-' + driver['label']
            if not (output / (label + '.json')).exists():
                pending.append((case, driver, label))
    environment = {'LD_LIBRARY_PATH': '/data/user/0/' + args.app + '/files/imagefs/usr/lib:/system/lib64',
                   'LD_PRELOAD': '/system/lib64/libcrypto.so', 'RADV_XCLIPSE_ADPF': '0',
                   'QUASAR_LOG': '0', 'QUASAR_DIAG': '0', 'QUASAR_BCN_COMPRESSED': '0'}
    for item in args.env:
        key, value = item.split('=', 1)
        if not re.fullmatch(r'[A-Z][A-Z0-9_]*', key) or not re.fullmatch(r'[A-Za-z0-9_.:/-]*', value):
            raise ValueError('Invalid environment entry: ' + item)
        environment[key] = value
    print('SEEDED_PLAN', len(cases), 'per driver;', len(pending), 'pending', flush=True)
    for batch_start in range(0, len(pending), args.batch_size):
        # Temperatures are recorded per batch as evidence; the runner never pauses on them (AGENTS.md).
        if faux_active():
            raise RuntimeError('Faux benchmark active; no GPU batch submitted')
        temperature = battery()
        chunk = pending[batch_start:batch_start + args.batch_size]
        script = 'cd ' + shlex.quote(base) + '\n'
        for case, driver, label in chunk:
            env = {**environment, 'BCN_INPUT_BLOCKS': base + '/fixtures/' + case['input_file'],
                   'BCN_ASSET_SIZE': f"{case['width']}x{case['height']}",
                   'BCN_ASSET_LEVELS': str(case['levels']), 'BCN_ASSET_MIP': str(case['selected_mip']),
                   'BCN_ASSET_LAYERS': str(case['layers']), 'BCN_ASSET_SLICE': str(case['selected_slice'])}
            command = ['env', *[k + '=' + v for k, v in env.items()], 'timeout', '-s', 'KILL', '60',
                       base + '/vk-bcn-pattern-probe', base + '/' + driver['label'] + '.so', base,
                       case['format'], case['scene'], case['api']]
            script += 'echo QCASE_BEGIN=' + label + '\n'
            script += 'before=$(cat /sys/kernel/gpu/gpu_info)\necho QFAULT_BEFORE="$before"\n'
            script += 'echo QCLOCK_BEFORE=$(cat /sys/kernel/gpu/gpu_clock)\n'
            script += shlex.join(command) + '\ncode=$?\necho QEXIT=$code\n'
            script += 'echo QCLOCK_AFTER=$(cat /sys/kernel/gpu/gpu_clock)\n'
            script += 'after=$(cat /sys/kernel/gpu/gpu_info)\necho QFAULT_AFTER="$after"\n'
            script += 'echo QCASE_END=' + label + '\n'
            script += '[ "$before" = "$after" ] || exit 91\n[ "$code" -ne 137 ] || exit 92\n'
        started = time.time()
        result = shell(script, timeout=600)
        log = result.stdout + result.stderr
        (output / f'batch-{batch_start:04d}.log').write_bytes(log)
        log = log.replace(b'\r\n', b'\n')
        active_after = faux_active()
        for case, driver, label in chunk:
            begin, end = ('QCASE_BEGIN=' + label + '\n').encode(), ('QCASE_END=' + label).encode()
            if begin not in log or end not in log:
                continue
            block = log.split(begin, 1)[1].split(end, 1)[0]
            text = block.decode(errors='replace')
            fields = {key: re.search(r'^' + key + r'=(.*)$', text, re.M)[1]
                      for key in ['QFAULT_BEFORE', 'QFAULT_AFTER', 'QCLOCK_BEFORE', 'QCLOCK_AFTER', 'QEXIT']}
            passed = fields['QEXIT'] == '0' and 'bcn_pattern=PASS' in text and 'guard_violations=0' in text
            row = {'case': case['name'], 'driver_label': driver['label'], 'driver_sha256': driver['sha256'],
                   'probe_sha256': artifacts['vk-bcn-pattern-probe'], 'input_sha256': case['input_sha256'],
                   'exit': int(fields['QEXIT']), 'status': 'PASS' if passed else 'FAIL',
                   'gpu_before': fields['QFAULT_BEFORE'], 'gpu_after': fields['QFAULT_AFTER'],
                   'clock_before': fields['QCLOCK_BEFORE'], 'clock_after': fields['QCLOCK_AFTER'],
                   'battery_before_batch_c': temperature, 'battery_after_batch_c': battery(),
                   'concurrent_faux_after': active_after, 'time_started_batch_unix': started,
                   'oracle_result': next((line for line in text.splitlines() if line.startswith('bcn_pattern=')), ''),
                   'raw_log_sha256': digest(block)}
            (output / (label + '.log')).write_bytes(block)
            (output / (label + '.json')).write_text(json.dumps(row, indent=2) + '\n')
            print(label, row['status'], row['oracle_result'], flush=True)
            if row['gpu_before'] != row['gpu_after']:
                raise RuntimeError('GPU fault counters changed; stop all tests')
        if active_after:
            raise RuntimeError('Concurrent Faux benchmark; exclude interrupted batch')
        if result.returncode:
            raise RuntimeError('Device batch interrupted: ' + str(result.returncode))
    rows = []
    for case in cases:
        for driver in drivers:
            rows.append(json.loads((output / (case['name'] + '-' + driver['label'] + '.json')).read_bytes()))
    failed = [r for r in rows if r['status'] != 'PASS']
    (output / 'summary.json').write_text(json.dumps({'cases': len(rows), 'failures': len(failed),
        'driver_counts': {d['label']: sum(r['driver_label'] == d['label'] for r in rows) for d in drivers},
        'records': rows}, indent=2) + '\n')
    print('SEEDED_COMPLETE', len(rows), 'failures', len(failed), flush=True)
    return bool(failed)


if __name__ == '__main__':
    raise SystemExit(main())
