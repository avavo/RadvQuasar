"""Compare Samsung, Quasar partial ASTC and opt-in full ASTC without changing app settings."""
import argparse
import datetime
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--adb', type=Path, required=True)
parser.add_argument('--serial', required=True)
parser.add_argument('--probe', type=Path, required=True)
parser.add_argument('--fixtures', type=Path, required=True)
parser.add_argument('--candidate', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--cohorts', nargs='+', choices=['stock', 'partial', 'full'], default=['stock', 'partial', 'full'])
args = parser.parse_args()
adb = [str(args.adb.resolve()), '-s', args.serial]
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()


def shell(command, timeout=30):
    return subprocess.check_output([*adb, 'shell', command], timeout=timeout)


def counters():
    result = subprocess.run([*adb, 'shell', 'cat /sys/kernel/gpu/gpu_info'], capture_output=True, timeout=10)
    return {k: int(v) for k, v in re.findall(rb'"(GHG_S|GTO_S|GPF_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"', result.stdout)}


if subprocess.check_output([*adb, 'get-state'], timeout=10).strip() != b'device':
    raise SystemExit('ADB unavailable')
running = shell('ps -A -o NAME').decode(errors='replace').splitlines()
if any('eden_emulator' in n or n.startswith('com.winlator') for n in running):
    raise SystemExit('Eden or Winlator is active; no probe was launched')
build = json.loads((args.probe / 'build.json').read_bytes())
fixtures = json.loads((args.fixtures / 'fixtures.json').read_bytes())
if build.get('target') != 'aarch64-linux-android34' or len(fixtures['fixtures']) != 28:
    raise SystemExit('Android probe and all 28 ASTC fixtures are required')
transfers = [(args.probe / entry['path'], entry['path'], entry['sha256']) for entry in build['outputs']]
transfers += [(args.fixtures / entry['path'], entry['path'], entry['sha256']) for entry in fixtures['fixtures']]
for path, _, digest in transfers:
    if sha(path) != digest:
        raise SystemExit('Input differs from manifest: ' + str(path))
if b'quasar940-native-astc-ldr-v1' not in args.candidate.read_bytes():
    raise SystemExit('Candidate lacks native ASTC LDR mode')
transfers.append((args.candidate, 'candidate.so', sha(args.candidate)))
if args.output.exists():
    raise SystemExit('Choose a fresh output directory')
args.output.mkdir(parents=True)
stamp = datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%SZ')
remote = '/data/local/tmp/quasar-native-astc-' + stamp
shell('mkdir -p ' + shlex.quote(remote + '/spv'))
for path, name, digest in transfers:
    destination = remote + '/' + name.replace('\\', '/')
    subprocess.run([*adb, 'push', str(path), destination], check=True, capture_output=True, timeout=30)
    if shell('sha256sum ' + shlex.quote(destination)).decode().split()[0] != digest:
        raise SystemExit('Transferred input differs: ' + name)
shell('chmod 700 ' + shlex.quote(remote + '/vk-native-astc-probe'))
report = {'candidate_sha256': sha(args.candidate), 'probe': build, 'fixtures': fixtures,
          'remote': remote, 'complete': False, 'native_validation_passed': False, 'games_tested': False, 'runs': []}


def save():
    (args.output / 'results.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')


save()
try:
    for cohort in args.cohorts:
        for entry in fixtures['fixtures']:
            for filtering in ['nearest', 'linear']:
                label = f"{cohort}-{entry['format']}-{filtering}"
                before = counters()
                env = {'MESA_SHADER_CACHE_DISABLE': 'true', 'RADV_XCLIPSE_EXP_VM': '1',
                       'RADV_XCLIPSE_NATIVE_ASTC': '2' if cohort == 'full' else '1'}
                command = ['timeout', '-s', 'KILL', '25', 'env', *[f'{k}={v}' for k, v in env.items()],
                           remote + '/vk-native-astc-probe', 'system' if cohort == 'stock' else remote + '/candidate.so',
                           remote + '/spv', remote + '/' + entry['path'], filtering]
                result = subprocess.run([*adb, 'shell', shlex.join(command)], capture_output=True, timeout=35)
                (args.output / (label + '.txt')).write_bytes(result.stdout + result.stderr)
                after = counters()
                summary = re.search(rb'native_astc_probe=(PASS|FAIL) cases=(\d+) failed=(\d+)', result.stdout)
                skipped = result.returncode == 3 and b'native_astc_probe=SKIP' in result.stdout
                record = {'label': label, 'environment': env, 'exit_code': result.returncode,
                          'before': {k.decode(): v for k, v in before.items()},
                          'after': {k.decode(): v for k, v in after.items()},
                          'result': 'SKIP' if skipped else summary[1].decode() if summary else 'ERROR',
                          'cases': int(summary[2]) if summary else 0,
                          'failed': int(summary[3]) if summary else None}
                report['runs'].append(record); save()
                print(label, record['result'], flush=True)
                if any(after[k] > before[k] for k in before.keys() & after.keys()):
                    raise SystemExit('GPU reset/fault/timeout counter increased; stopped')
                if cohort == 'full' and b'ASTC_CAP feature=1 formats=28 control=0' not in result.stdout:
                    raise SystemExit('Full ASTC mode does not meet the Eden feature gate')
                if not skipped and (not summary or int(summary[2]) != 12 or
                                    result.returncode != (1 if int(summary[3]) else 0)):
                    raise SystemExit('Probe did not finish normally: ' + label)
    report['complete'] = True
    full = [r for r in report['runs'] if r['label'].startswith('full-')]
    report['native_validation_passed'] = len(full) == 56 and all(r['result'] == 'PASS' for r in full)
finally:
    save()
print('native_astc_matrix=COMPLETE; games_tested=false')
