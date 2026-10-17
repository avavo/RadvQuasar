"""Run hash-verified material controls without changing any application's driver or settings."""
import argparse
import datetime
import hashlib
import itertools
import json
from pathlib import Path
import re
import shlex
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--adb', type=Path, required=True)
parser.add_argument('--serial', required=True)
parser.add_argument('--probe', type=Path, required=True)
parser.add_argument('--candidate', type=Path, required=True)
parser.add_argument('--baseline', type=Path)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--formats', nargs='+', choices=['rgba8', 'bgra8', 'srgb8', 'rgba16f'],
                    default=['rgba8', 'bgra8', 'srgb8', 'rgba16f'])
parser.add_argument('--links', nargs='+', choices=['mono', 'gpl'], default=['mono'])
parser.add_argument('--cohorts', nargs='+',
                    choices=['samsung', 'baseline', 'candidate_vm0', 'candidate_vm1', 'candidate_nodcc'],
                    default=['samsung', 'baseline', 'candidate_vm0', 'candidate_vm1'])
args = parser.parse_args()
adb = [str(args.adb.resolve()), '-s', args.serial]
sha = lambda data: hashlib.sha256(data).hexdigest()


def call(*arguments, timeout=30):
    return subprocess.run([*adb, *arguments], capture_output=True, timeout=timeout, check=True).stdout


def shell(command, timeout=30):
    return call('shell', command, timeout=timeout)


def counters():
    result = subprocess.run([*adb, 'shell', 'cat /sys/kernel/gpu/gpu_info'], capture_output=True, timeout=10)
    text = result.stdout.decode(errors='replace')
    return {name: int(value) for name, value in re.findall(r'"(GHG_S|GTO_S|GPF_S)"\s*:\s*"(\d+)"', text)}


if call('get-state').strip() != b'device':
    raise SystemExit('ADB device is unavailable')
if not args.candidate.is_file() or (args.baseline and not args.baseline.is_file()):
    raise SystemExit('Candidate or baseline library is missing')
running = shell('ps -A -o NAME').decode(errors='replace').splitlines()
if any('eden_emulator' in name or name.startswith('com.winlator') for name in running):
    raise SystemExit('Eden or Winlator is active; no probes were launched')
build = json.loads((args.probe / 'build.json').read_bytes())
if build.get('target') != 'aarch64-linux-android34':
    raise SystemExit('The device runner requires the Android probe build')
for entry in build['outputs']:
    if sha((args.probe / entry['path']).read_bytes()) != entry['sha256']:
        raise SystemExit('Probe differs from build manifest: ' + entry['path'])
candidate_bytes = args.candidate.read_bytes()
for marker in [b'quasar940-exp-vm-default-v1', b'RADV_XCLIPSE_EXP_VM']:
    if marker not in candidate_bytes:
        raise SystemExit('Candidate lacks the export-VM fix: ' + marker.decode())
if args.output.exists():
    raise SystemExit('Choose a fresh output directory')
args.output.mkdir(parents=True)
stamp = datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%SZ')
remote = '/data/local/tmp/quasar-material-' + stamp
shell('mkdir -p ' + shlex.quote(remote + '/spv'))


def push_verified(source, destination):
    call('push', str(source), destination)
    actual = shell('sha256sum ' + shlex.quote(destination)).decode().split()[0]
    expected = sha(source.read_bytes())
    if actual != expected:
        raise SystemExit('Transferred file differs: ' + destination)
    return expected


for entry in build['outputs']:
    push_verified(args.probe / entry['path'], remote + '/' + entry['path'].replace('\\', '/'))
shell('chmod 700 ' + shlex.quote(remote + '/vk-material-export-probe'))
candidate_sha = push_verified(args.candidate, remote + '/candidate.so')
cohorts = [('samsung', 'system', {})]
if args.baseline:
    baseline_sha = push_verified(args.baseline, remote + '/baseline.so')
    cohorts.append(('baseline', remote + '/baseline.so', {}))
else:
    baseline_sha = None
cohorts += [('candidate_vm0', remote + '/candidate.so', {'RADV_XCLIPSE_EXP_VM': '0'}),
            ('candidate_vm1', remote + '/candidate.so', {'RADV_XCLIPSE_EXP_VM': '1'}),
            ('candidate_nodcc', remote + '/candidate.so',
             {'RADV_XCLIPSE_EXP_VM': '1', 'RADV_XCLIPSE_NODCC': '1'})]
cohorts = [cohort for cohort in cohorts if cohort[0] in args.cohorts]
report = {'started_utc': stamp, 'remote': remote, 'candidate_sha256': candidate_sha,
          'baseline_sha256': baseline_sha, 'probe_build': build, 'runs': [], 'complete': False}


def save():
    (args.output / 'results.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')


save()
try:
    for cohort, driver, options in cohorts:
        for fmt, shader, targets, depth, link in itertools.product(
                args.formats, ['kill', 'demote'], ['1', '2'], ['implicit', 'explicit'], args.links):
            label = '-'.join([cohort, fmt, shader, targets, depth, link])
            before = counters()
            environment = {'MESA_SHADER_CACHE_DISABLE': 'true', **options}
            command = ['timeout', '-s', 'KILL', '25', 'env',
                       *[key + '=' + value for key, value in environment.items()],
                       remote + '/vk-material-export-probe', driver, remote + '/spv',
                       fmt, shader, targets, depth, link]
            result = subprocess.run([*adb, 'shell', shlex.join(command)], capture_output=True, timeout=35)
            log = result.stdout + b'\nSTDERR\n' + result.stderr
            (args.output / (label + '.txt')).write_bytes(log)
            after = counters()
            summary = re.search(rb'material_export_probe=(PASS|FAIL) cases=(\d+) failed=(\d+)', result.stdout)
            skipped = b'material_export_probe=SKIP' in result.stdout and result.returncode == 3
            record = {'label': label, 'exit_code': result.returncode, 'before': before, 'after': after,
                      'environment': environment, 'result': 'SKIP' if skipped else
                      summary[1].decode() if summary else 'ERROR',
                      'cases': int(summary[2]) if summary else 0,
                      'failed': int(summary[3]) if summary else None}
            report['runs'].append(record)
            save()
            print(label, record['result'], 'failed=' + str(record['failed']), flush=True)
            if any(after[key] > before[key] for key in before.keys() & after.keys()):
                raise SystemExit('GPU fault counter increased; remaining probes were stopped')
            if not skipped and (not summary or int(summary[2]) != 72 or
                                result.returncode != (1 if int(summary[3]) else 0)):
                raise SystemExit('Probe did not complete normally: ' + label)
    report['complete'] = True
finally:
    save()
print('material_export_matrix=COMPLETE (per-case results in results.json)')
