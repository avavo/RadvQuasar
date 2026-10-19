"""Validate the opt-in on the device against r7 defaults and the Arm ASTC decoder."""
import argparse
import ast
import hashlib
import importlib.util
import json
import math
import os
from pathlib import Path
import re
import shlex
import subprocess
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--session', type=Path, required=True)
parser.add_argument('--adb', default='adb')
parser.add_argument('--astcenc', type=Path, required=True)
args = parser.parse_args()
ROOT = Path(__file__).resolve().parents[2]
session = args.session.resolve()
out = session / 'device'
out.mkdir(exist_ok=False)
adb = [args.adb, '-s', os.environ['QUASAR_ADB_SERIAL']]
remote = '/data/local/tmp/' + session.name
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
shared = Path(__file__).with_name('test-port-expanded-device.py')
tree = ast.parse(shared.read_text(encoding='utf-8'))
definitions = [n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name in ['shell', 'state', 'run']]
assert len(definitions) == 3
exec(compile(ast.Module(body=definitions, type_ignores=[]), str(shared), 'exec'))
baseline = {'MESA_SHADER_CACHE_DISABLE': 'true', 'RADV_XCLIPSE_ADPF': '0', 'QUASAR_LOG': '0',
            'QUASAR_DIAG': '0', 'QUASAR_BCN_COMPRESSED': '1', 'QUASAR_BC5_ASTC': '1',
            'QUASAR_BC5_ASTC_3D': '1', 'QUASAR_BC6H_RGB9E5': '0', 'RADV_XCLIPSE_BC7_ALIAS': '0'}
initial = state()
assert shell('getprop ro.product.model').strip() == 'SM-S926B'
assert not shell('getprop debug.quasar_bc7_astc_8x8').strip(), 'Default control requires an unset property'
assert shell('test ! -e ' + remote + ' && echo fresh').strip() == 'fresh'
shell('mkdir ' + remote)
seed = 0x9408bc7
data = bytearray()
for i in range(5*3):
    block = bytearray()
    for _ in range(4):
        seed ^= (seed << 13) & 0xffffffff
        seed ^= seed >> 17
        seed ^= (seed << 5) & 0xffffffff
        block += seed.to_bytes(4, 'little')
    mode = i % 8
    block[0] = (block[0] & (255 << (mode+1))) | (1 << mode)
    data += block
(session / 'seeded17x9.blocks').write_bytes(data)
files = {'parent.so': ROOT / 'quasar/build-port-policy-r7-20261019/vulkan.quasar.so',
         'candidate.so': session / 'vulkan.quasar.so', 'seeded17x9.blocks': session / 'seeded17x9.blocks',
         'vk-cache-identity-probe': ROOT / 'quasar/build-port-policy-r2-20261019/native-probes/vk-cache-identity-probe'}
for p in (session / 'probes-validated').iterdir():
    if p.name.startswith('vk-') or p.suffix == '.spv':
        files[p.name] = p
for name, local in files.items():
    subprocess.run([*adb, 'push', str(local), remote + '/' + name], check=True, capture_output=True, timeout=30)
    assert shell('sha256sum ' + remote + '/' + name).split()[0] == sha(local)
shell('chmod 700 ' + ' '.join(remote + '/' + n for n in files if n.startswith('vk-')))
spec = importlib.util.spec_from_file_location('tga', ROOT / 'quasar/scripts/test-astc-pack.py')
tga = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tga)
result = {'status': 'INCOMPLETE', 'games_tested': False, 'thermal_stop_enabled': False,
          'battery_stop_enabled': False, 'app_driver_selection_changed': False, 'initial': initial,
          'runner_sha256': sha(Path(__file__)), 'shared_runner_sha256': sha(shared),
          'file_sha256': {n: sha(p) for n, p in files.items()}, 'oracle_sha256': sha(args.astcenc),
          'host_encoder_sha256': sha(session / 'host/bc7-astc8-host.exe'),
          'default_pairs': [], 'enabled': [], 'queries': []}


def save():
    (out / 'results.json').write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8')


def pattern(name, label, fmt, variant, options=None, seeded=False, oracle=False):
    directory = remote + '/' + name
    shell('mkdir ' + directory)
    environment = {'TMPDIR': directory, 'BCN_DUMP_REFERENCE': '1', 'BCN_REPORT_ALLOCATION': '1', **(options or {})}
    if seeded:
        environment.update(BCN_INPUT_BLOCKS=remote+'/seeded17x9.blocks', BCN_ASSET_SIZE='17x9')
    record, text = run(name, 'vk-bcn-pattern-probe', [remote+'/'+label+'.so', remote, fmt, variant, 'core'], environment)
    lines = [s for s in text.splitlines() if s.startswith('bcn_pattern=')]
    assert record['exit_code'] in [0, 1] and len(lines) == 1, text[-4000:]
    line = lines[0]
    assert 'guard_violations=0 ' in line and 'bcn_queries=PASS ' in text
    passed = line.startswith('bcn_pattern=PASS ')
    assert record['exit_code'] == (0 if passed else 1)
    width, height = map(int, re.search(r' size=(\d+)x(\d+) ', line).groups())
    payloads = {}
    for suffix in ['', '.reference']:
        content = subprocess.check_output([*adb, 'exec-out', 'cat',
            directory+'/'+fmt+'-'+variant+suffix+'.rgba'], timeout=20)
        assert len(content) == width*height*(16 if variant == 'float' else 4)
        path = out / (name+suffix+'.rgba')
        path.write_bytes(content)
        payloads[suffix] = content
    record.update(result=line, cpu_quality_status='PASS' if passed else 'FAIL', format=fmt, variant=variant,
                  pixel_sha256=hashlib.sha256(payloads['']).hexdigest(),
                  reference_sha256=hashlib.sha256(payloads['.reference']).hexdigest(),
                  dimensions=[width, height], allocation_lines=[s for s in text.splitlines() if s.startswith('bcn_allocation ')])
    if oracle:
        prefix = out / (name+'-oracle')
        source = session / 'seeded17x9.blocks' if seeded else out / (name+'.reference.rgba')
        mode = 'bc7' if seeded else 'rgba'
        subprocess.run([str(session/'host/bc7-astc8-host.exe'), str(source), str(prefix.with_suffix('.astc')),
                        str(width), str(height), mode], check=True, capture_output=True)
        srgb = (fmt == 'bc7s') != (variant == 'viewalias')
        assert seeded or not srgb, 'sRGB oracle requires original BC7 blocks'
        subprocess.run([str(args.astcenc), '-ds' if srgb else '-dl', str(prefix.with_suffix('.astc')),
                        str(prefix.with_suffix('.tga')), '-silent'], check=True, capture_output=True)
        expected, w, h = tga.read_tga(prefix.with_suffix('.tga'))
        assert (w, h) == (width, height)
        if srgb:
            linear = bytearray(expected)
            for i, value in enumerate(linear):
                if i % 4 == 3: continue
                v = value/255
                linear[i] = math.floor((v/12.92 if v <= .04045 else ((v+.055)/1.055)**2.4)*255+.5)
            expected = bytes(linear)
        differences = [abs(a-b) for a, b in zip(expected, payloads[''])]
        tolerance = 2 if srgb else 1
        record['arm_oracle'] = {'max_error_255': max(differences), 'tolerance': tolerance,
            'wrong_components': sum(e > tolerance for e in differences),
            'mean_error_255': sum(differences)/len(differences),
            'host_astc_sha256': sha(prefix.with_suffix('.astc')), 'srgb': srgb}
        if record['arm_oracle']['wrong_components']:
            result['enabled'].append(record);save()
            raise RuntimeError('GPU/Arm oracle mismatch: '+name+' '+str(record['arm_oracle']))
    print(name, 'CPU='+record['cpu_quality_status'],
          'Arm='+str(record.get('arm_oracle', {}).get('max_error_255', 'not-compared')), flush=True)
    return record


for label, options in [('parent', {}), ('candidate', {}), ('candidate', {'QUASAR_BC7_ASTC_8X8': '1'})]:
    suffix = label+('-enabled' if options else '-default')
    for binary in ['vk-cache-identity-probe', 'vk-bcn-allocation-probe']:
        record, text = run(suffix+'-'+binary, binary, [remote+'/'+label+'.so'], options)
        assert record['exit_code'] == 0 and '=FAIL' not in text
        marker = 'cache_uuid=' if binary == 'vk-cache-identity-probe' else 'bcn_allocation_probe=PASS '
        assert marker in text
        record.update(status='PASS', result_lines=[s for s in text.splitlines()
            if s.startswith(('cache_uuid=', 'bcn_memory ', 'bcn_allocation_probe='))])
        result['queries'].append(record);save()
    print(suffix, 'queries=PASS', flush=True)
uuid = [[s for s in r['result_lines'] if s.startswith('cache_uuid=')] for r in result['queries']
        if r['name'].endswith('vk-cache-identity-probe')]
assert uuid[0] == uuid[1] and uuid[1] != uuid[2]
enabled_options = {'QUASAR_BC7_ASTC_8X8': '1'}
for variant in ['tiny', 'tight', 'padded', 'unaligned', 'mip', 'mipbatch', 'array', 'volume',
                'imagecopy', 'blockcopy', 'multiregion', 'subblocks']:
    record = pattern('enabled-bc7-'+variant, 'candidate', 'bc7', variant, enabled_options, oracle=True)
    result['enabled'].append(record);save()
for fmt in ['bc7', 'bc7s']:
    for variant in ['tight', 'viewalias']:
        record = pattern('seeded-'+fmt+'-'+variant, 'candidate', fmt, variant,
                         enabled_options, seeded=True, oracle=True)
        result['enabled'].append(record);save()
record = pattern('enabled-mode2-alias', 'candidate', 'bc7', 'tight',
    {**enabled_options, 'QUASAR_BCN_COMPRESSED': '2', 'RADV_XCLIPSE_BC7_ALIAS': '1'}, oracle=True)
assert record['pixel_sha256'] == next(r for r in result['enabled'] if r['name']=='enabled-bc7-tight')['pixel_sha256']
result['enabled'].append(record);save()
for name, fmt, options in [('enabled-bc5-unaffected', 'bc5', enabled_options),
                          ('enabled-native-disabled-fallback', 'bc7', {**enabled_options,
                           'RADV_XCLIPSE_NATIVE_ASTC': '0', 'QUASAR_BC5_ASTC': '0'})]:
    record = pattern(name, 'candidate', fmt, 'tight', options)
    if fmt == 'bc7': assert record['cpu_quality_status'] == 'PASS'
    result['enabled'].append(record);save()
for fmt, variant in [('bc4', 'tight'), ('bc5', 'tight'), ('bc6u', 'float'), ('bc7', 'tight'),
                     ('bc7', 'mipbatch'), ('bc7', 'subblocks'), ('bc7s', 'tight'), ('bc7s', 'viewalias')]:
    pair = [pattern(label+'-default-'+fmt+'-'+variant, label, fmt, variant) for label in ['parent', 'candidate']]
    assert all(pair[0][k] == pair[1][k] for k in ['result', 'pixel_sha256', 'reference_sha256', 'allocation_lines'])
    result['default_pairs'].append({'format': fmt, 'variant': variant, 'status': 'A_B_IDENTICAL', 'runs': pair});save()
result['final'] = state()
assert result['final']['faults'] == initial['faults']
result['status'] = 'PASS';save()
print('bc7_astc8_device=PASS default_pairs=8 enabled_cases=19 queries=6 game_tested=0', flush=True)
