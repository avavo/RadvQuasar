"""Require explicit pipeline-cache hits across the exact paired device binaries."""
import argparse
import ast
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import time

ROOT = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--session', type=Path, required=True)
parser.add_argument('--adb', default='adb')
args = parser.parse_args()
session = args.session.resolve()
previous = json.loads((session / 'device/results.json').read_bytes())
assert previous['status'] == 'PASS', 'Finish the sequential graphics controls first'
adb = [args.adb, '-s', os.environ['QUASAR_ADB_SERIAL']]
remote = '/data/local/tmp/' + session.name
out = session / 'cache-device'
out.mkdir(exist_ok=False)
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
baseline = {'MESA_SHADER_CACHE_DISABLE': 'true', 'RADV_XCLIPSE_ADPF': '0',
            'QUASAR_LOG': '0', 'QUASAR_DIAG': '0'}
# Execute only the common guard and bounded runner definitions, never its test suite.
shared = Path(__file__).with_name('test-port-expanded-device.py')
tree = ast.parse(shared.read_text(encoding='utf-8'))
definitions = [node for node in tree.body if isinstance(node, ast.FunctionDef)
               and node.name in ['shell', 'state', 'run']]
assert len(definitions) == 3
exec(compile(ast.Module(body=definitions, type_ignores=[]), str(shared), 'exec'))
initial = state()
assert initial['faults'] == previous['final']['faults']
for name in ['candidate.so', 'parent.so']:
    assert shell('sha256sum ' + remote + '/' + name).split()[0] == previous['file_sha256'][name]
files = [p for p in (session / 'cache-probe').iterdir() if p.name.startswith('vk-') or p.suffix == '.spv']
for local in files:
    destination = remote + '/' + local.name
    subprocess.run([*adb, 'push', str(local), destination], check=True, capture_output=True, timeout=30)
    assert shell('sha256sum ' + destination).split()[0] == sha(local)
shell('chmod 700 ' + remote + '/vk-pipeline-cache-reuse-probe')
result = {'status': 'INCOMPLETE', 'initial': initial, 'games_tested': False,
          'app_driver_selection_changed': False, 'thermal_stop_enabled': False,
          'battery_stop_enabled': False, 'runner_sha256': sha(Path(__file__)),
          'shared_runner_sha256': sha(shared), 'parent_device_results_sha256': sha(session / 'device/results.json'),
          'file_sha256': {**{n: previous['file_sha256'][n] for n in ['parent.so', 'candidate.so']},
                          **{p.name: sha(p) for p in files}}, 'runs': [], 'blobs': {}}
cases = [(label + '-empty', label, 'empty', label) for label in ['parent', 'candidate']]
for seed, reader in [('parent', 'candidate'), ('candidate', 'parent')]:
    cases += [(seed + '-write', seed, 'write', seed),
              (reader + '-read-' + seed, reader, 'read', seed),
              (seed + '-read-' + seed, seed, 'read', seed)]
hashes = set()
for name, label, mode, seed in cases:
    path = remote + '/' + seed + '-graphics.cache'
    if mode == 'write':
        assert shell('test ! -e ' + path + ' && echo fresh').strip() == 'fresh'
    record, text = run(name, 'vk-pipeline-cache-reuse-probe',
                        [remote + '/' + label + '.so', remote, mode, path])
    record.update(mode=mode, label=label, seed=seed,
                  result_lines=[s for s in text.splitlines() if s.startswith('cache_')])
    result['runs'].append(record)
    (out / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    assert record['exit_code'] == 0 and '=FAIL' not in text, text[-4000:]
    if mode == 'empty':
        assert 'cache_empty_control=PASS compile_required=1 gpu_draw_submitted=0' in text
    else:
        assert 'cache_reuse_probe=PASS ' in text and 'wrong=0 guard_violations=0 game_tested=0' in text
        hashes.add(re.search(r' hash=([a-f0-9]+) ', text)[1])
        assert len(hashes) == 1
        if mode == 'read':
            assert 'pipelines=2 application_hits=2 fail_on_compile=1' in text
            assert 'cache_header=PASS ' in text
        else:
            blob = subprocess.check_output([*adb, 'exec-out', 'cat', path], timeout=20)
            (out / (seed + '.cache')).write_bytes(blob)
            result['blobs'][seed] = {'bytes': len(blob), 'sha256': hashlib.sha256(blob).hexdigest()}
    record['status'] = 'PASS'
    print(name, 'PASS', flush=True)
result['final'] = state()
assert result['final']['faults'] == initial['faults']
result['status'] = 'PASS'
(out / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print('pipeline_cache_interchange=PASS runs=8 warm_pipeline_hits=8 game_tested=0', flush=True)
