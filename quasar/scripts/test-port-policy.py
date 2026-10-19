"""Compare the actual baseline and candidate clear/PM4 bodies with host dependency stubs."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--zig', type=Path, required=True)
p.add_argument('--mesa-build', type=Path, required=True)
p.add_argument('--baseline-ref', required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
baseline = subprocess.check_output(['git', 'rev-parse', a.baseline_ref + '^{commit}'], cwd=root, text=True).strip()
a.output.mkdir(parents=True, exist_ok=False)

def read_revision(name):
    return subprocess.check_output(['git', 'show', baseline + ':' + name], cwd=root).decode().replace('\r\n', '\n')

def function(text, signature):
    begin = text.index(signature)
    cursor = text.index('{', begin)
    depth = 1
    end = cursor + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[begin:end]

def macro(text):
    begin = text.index('#define __ac_cmdbuf_set_reg_seq(')
    return text[begin:text.index('\n\n', begin)]

clear_path = 'mesa/src/amd/vulkan/meta/radv_meta_clear.c'
packet_path = 'mesa/src/amd/common/ac_cmdbuf.h'
prior_clear, prior_packet = read_revision(clear_path), read_revision(packet_path)
current_clear = (root / clear_path).read_text()
current_packet = (root / packet_path).read_text()
clear_body = function(prior_clear, 'static bool\nradv_try_linear_fill_clear(')
candidate_body = function(current_clear, 'static bool\nradv_try_linear_fill_clear(')
sequence = function(current_packet, 'static inline uint32_t\nquasar_cmdbuf_register_sequence(')
cases = [
    ('linear-clear', 'quasar/tests/port-linear-clear-harness.c.in', {
        '@BASELINE_CLEAR@': clear_body.replace('radv_try_linear_fill_clear(', 'baseline_clear(', 1),
        '@CANDIDATE_CLEAR@': candidate_body.replace('radv_try_linear_fill_clear(', 'candidate_clear(', 1),
    }),
    ('port-bindings', 'quasar/tests/port-register-harness.c.in', {
        '@BASELINE_PACKET@': macro(prior_packet).replace('__ac_cmdbuf_set_reg_seq', 'baseline_packet'),
        '@CANDIDATE_SEQUENCE@': sequence,
        '@CANDIDATE_PACKET@': macro(current_packet).replace('__ac_cmdbuf_set_reg_seq', 'candidate_packet'),
    }),
]
records = []
for name, template, replacements in cases:
    source = (root / template).read_text()
    for marker, body in replacements.items():
        assert source.count(marker) == 1
        source = source.replace(marker, body)
    path = a.output / (name + '.c')
    path.write_text(source, encoding='utf-8', newline='\n')
    binary = a.output / (name + '.exe')
    command = [str(a.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
               '-I' + str(root / 'quasar/include'), '-I' + str(a.mesa_build / 'src/amd/common'),
               str(path), '-o', str(binary)]
    built = subprocess.run(command, capture_output=True, text=True)
    (a.output / (name + '-build.log')).write_text(built.stdout + built.stderr)
    if built.returncode:
        raise RuntimeError(built.stderr)
    run = subprocess.run([str(binary)], capture_output=True, text=True)
    (a.output / (name + '.log')).write_text(run.stdout + run.stderr)
    if run.returncode or not run.stdout.startswith('PASS '):
        raise RuntimeError(run.stdout + run.stderr)
    record = {'name': name, 'status': 'PASS', 'result': run.stdout.strip(),
              'generated_source_sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
              'binary_sha256': hashlib.sha256(binary.read_bytes()).hexdigest()}
    records.append(record)
    print(run.stdout.strip(), flush=True)
inputs = [clear_path, packet_path, 'quasar/include/quasar_gpu_policy.h',
          'quasar/include/quasar_linear_clear.h', 'quasar/include/quasar_register_policy.h',
          'quasar/include/quasar_register_map.h', 'quasar/scripts/test-port-policy.py',
          *[template for _, template, _ in cases]]
summary = {'status': 'PASS', 'baseline_commit': baseline, 'gpu_work_submitted': False,
           'method': 'Actual baseline/candidate C bodies; dependencies stubbed; AMD register macros from the pinned build.',
           'records': records, 'inputs_lf_sha256': {
               name: hashlib.sha256((root / name).read_bytes().replace(b'\r\n', b'\n')).hexdigest()
               for name in inputs}}
(a.output / 'summary.json').write_text(json.dumps(summary, indent=2) + '\n', encoding='utf-8', newline='\n')
