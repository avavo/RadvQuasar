"""Resume after the dedicated-compute probe is skipped by the default single-family policy."""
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

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--session', type=Path, required=True)
parser.add_argument('--adb', default='adb')
args = parser.parse_args()
session = args.session.resolve()
out = session / 'device'
original = (out / 'results.json').read_bytes()
result = json.loads(original)
assert result['status'] == 'INCOMPLETE' and len(result['pairs']) == 84 and not result['controls']
assert not (out / 'results-before-resume.json').exists()
(out / 'results-before-resume.json').write_bytes(original)
adb = [args.adb, '-s', os.environ['QUASAR_ADB_SERIAL']]
remote = '/data/local/tmp/' + session.name
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
shared = Path(__file__).with_name('test-port-expanded-device.py')
assert sha(shared) == result['runner_sha256']
tree = ast.parse(shared.read_text(encoding='utf-8'))
definitions = [node for node in tree.body if isinstance(node, ast.FunctionDef)]
exec(compile(ast.Module(body=definitions, type_ignores=[]), str(shared), 'exec'))
initial = result['initial']
assert state()['faults'] == initial['faults']
for name, digest in result['file_sha256'].items():
    assert shell('sha256sum ' + remote + '/' + name).split()[0] == digest
baseline = {k: v for k, v in result['pairs'][0]['runs'][0]['environment'].items() if k != 'TMPDIR'}
result['resume'] = {'runner_sha256': sha(Path(__file__)), 'input_results_sha256': hashlib.sha256(original).hexdigest(),
    'reason': 'Default single-family queue policy cannot satisfy the dedicated-compute probe; keep SKIP and use a per-process opt-in for split-family controls.',
    'aborted_probe_log_sha256': sha(out / 'parent-bc3-async-cuphead.log'),
    'aborted_probe_state': 'Only its log persisted; not counted among fully recorded controls.'}
result['skips'] = []
for label in ['parent', 'candidate']:
    record, text = run(label + '-async-default-skip', 'vk-bcn-pattern-probe',
        [remote + '/' + label + '.so', remote, 'bc3', 'cuphead', 'core'], {'BCN_UPLOAD_QUEUE': 'compute'})
    assert record['exit_code'] == 3 and 'SKIP no dedicated compute queue' in text
    record.update(status='SKIP', reason='Default single-family queue policy has no dedicated compute family')
    result['skips'].append(record)
    save()
cases = [('bc3-async-split-cuphead', 'bc3', 'cuphead', 'core',
          {'BCN_UPLOAD_QUEUE': 'compute', 'RADV_XCLIPSE_SINGLE_QUEUE_FAMILY': '0'})]
pair_loop = [node for node in tree.body if isinstance(node, ast.For) and isinstance(node.target, ast.Tuple)
             and [getattr(n, 'id', '') for n in node.target.elts] == ['case', 'fmt', 'variant', 'api', 'options']]
assert len(pair_loop) == 1
exec(compile(ast.Module(body=pair_loop, type_ignores=[]), str(shared), 'exec'))
for variable in ['fmt', 'mode']:
    if variable == 'mode':
        baseline['RADV_XCLIPSE_SINGLE_QUEUE_FAMILY'] = '0'
    loops = [node for node in tree.body if isinstance(node, ast.For)
             and isinstance(node.target, ast.Name) and node.target.id == variable]
    assert len(loops) == 1
    exec(compile(ast.Module(body=loops, type_ignores=[]), str(shared), 'exec'))
result['final'] = state()
assert result['final']['faults'] == initial['faults']
result['status'] = 'PASS'
save()
print('expanded_device=PASS pairs=85 controls=18 skips=2 games_tested=0', flush=True)
