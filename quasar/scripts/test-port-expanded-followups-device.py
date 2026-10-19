"""Controls for quality failures found by the expanded BCn matrix."""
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
previous = json.loads((session / 'device/results.json').read_bytes())
assert previous['status'] == 'PASS'
out = session / 'followups'
out.mkdir(exist_ok=False)
adb = [args.adb, '-s', os.environ['QUASAR_ADB_SERIAL']]
remote = '/data/local/tmp/' + session.name
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
shared = Path(__file__).with_name('test-port-expanded-device.py')
tree = ast.parse(shared.read_text(encoding='utf-8'))
definitions = [node for node in tree.body if isinstance(node, ast.FunctionDef)
               and node.name in ['shell', 'state', 'run', 'save']]
assert len(definitions) == 4
exec(compile(ast.Module(body=definitions, type_ignores=[]), str(shared), 'exec'))
initial = state()
assert initial['faults'] == previous['final']['faults']
for name in ['candidate.so', 'parent.so', 'vk-bcn-pattern-probe']:
    assert shell('sha256sum ' + remote + '/' + name).split()[0] == previous['file_sha256'][name]
baseline = {k: v for k, v in previous['pairs'][0]['runs'][0]['environment'].items() if k != 'TMPDIR'}
result = {'status': 'INCOMPLETE', 'initial': initial, 'games_tested': False,
          'thermal_stop_enabled': False, 'battery_stop_enabled': False,
          'runner_sha256': sha(Path(__file__)), 'shared_runner_sha256': sha(shared),
          'parent_device_results_sha256': sha(session / 'device/results.json'),
          'file_sha256': previous['file_sha256'], 'pairs': []}
cases = [('control-bc6u-rgba16f-float', 'bc6u', 'float', 'core', {'QUASAR_BC6H_RGB9E5': '0'}),
         ('control-bc7-noalias-blockcopy', 'bc7', 'blockcopy', 'core',
          {'QUASAR_BCN_COMPRESSED': '2', 'RADV_XCLIPSE_BC7_ALIAS': '0'}),
         ('control-bc7-noalias-multiregion', 'bc7', 'multiregion', 'core',
          {'QUASAR_BCN_COMPRESSED': '2', 'RADV_XCLIPSE_BC7_ALIAS': '0'})]
# Reuse the exact pair validation loop, including raw readback sizes and CPU status.
loops = [node for node in tree.body if isinstance(node, ast.For) and
         isinstance(node.target, ast.Tuple) and
         [getattr(n, 'id', '') for n in node.target.elts] == ['case', 'fmt', 'variant', 'api', 'options']]
assert len(loops) == 1
exec(compile(ast.Module(body=loops, type_ignores=[]), str(shared), 'exec'))
contrast = {}
for control, measured in [('control-bc6u-rgba16f-float', 'bc6u-rgb9e5-float'),
                          ('control-bc7-noalias-blockcopy', 'bc7-alias-blockcopy'),
                          ('control-bc7-noalias-multiregion', 'bc7-alias-multiregion')]:
    first = next(p for p in previous['pairs'] if p['case'] == measured)['runs'][1]
    second = next(p for p in result['pairs'] if p['case'] == control)['runs'][1]
    contrast[measured] = {'control': control, 'pixels_identical': first['pixel_sha256'] == second['pixel_sha256'],
                          'measured': first['result'], 'control_result': second['result']}
result['contrasts'] = contrast
result['final'] = state()
assert result['final']['faults'] == initial['faults']
result['status'] = 'PASS'
save()
print('expanded_followups=PASS pairs=3 game_tested=0', flush=True)
