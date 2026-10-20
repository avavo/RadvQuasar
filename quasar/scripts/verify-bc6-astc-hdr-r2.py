"""Verify offline HDR encoder output and the bounded native-sampling diagnostic."""
import argparse
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import re
import struct
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--host', type=Path, required=True)
p.add_argument('--compute', type=Path, required=True)
p.add_argument('--actual', type=Path, required=True)
p.add_argument('--descriptor', type=Path, required=True)
p.add_argument('--probe', type=Path, required=True)
p.add_argument('--astcenc', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
out = a.output.resolve()
out.mkdir(exist_ok=False)
sha = lambda data: hashlib.sha256(data).hexdigest()
host = json.loads((a.host/'results.json').read_bytes())
compute = json.loads(a.compute.read_bytes())
descriptor = json.loads(a.descriptor.read_bytes())
assert host['status'] == 'PASS' and host['arm_half_output_equals_local_model']
for name, digest in host['source_lf_sha256'].items():
    assert sha((root/name).read_bytes().replace(b'\r\n', b'\n')) == digest, name
for name in ['encoder.spv', 'gpu-input.bin', 'gpu-expected.bin']:
    assert sha((a.host/name).read_bytes()) == compute['files_sha256'][name], name
assert sha(a.probe.read_bytes()) == descriptor['files_sha256']['probe']
assert compute['raw_logs_collected'] is False and descriptor['raw_logs_collected'] is False
assert compute['exit_code'] == 0 and 'cases=3585 wrong_bytes=0 guard_violations=0' in compute['result']
assert compute['before']['faults'] == compute['after']['faults']
cases = [(133, 'ldr', 0, 0), (133, 'hdr', 1, 704), (147, 'ldr', 1, 640), (147, 'hdr', 1, 1024)]
assert len(descriptor['records']) == len(cases)
diagnostics = []
for record, (fmt, payload, exit_code, wrong) in zip(descriptor['records'], cases):
    assert (record['format'], record['payload'], record['exit_code']) == (fmt, payload, exit_code)
    assert re.search(r'\bwrong='+str(wrong)+r' guard_violations=0\b', record['result'])
    assert record['before']['faults'] == record['after']['faults']
    diagnostics.append({'descriptor_format': fmt, 'payload': payload, 'wrong_components': wrong,
        'guards_intact': True, 'fault_counters_unchanged': True})
actual = a.actual.read_bytes()
assert actual == (a.host/'gpu-expected.bin').read_bytes() and len(actual) == 3585*32
accepted = [actual[pos:pos+16] for pos in range(0, len(actual), 32) if struct.unpack_from('<I', actual, pos+16)[0]]
assert len(accepted) == 1961
columns = 16
rows = (len(accepted)+columns-1)//columns
padding = rows*columns-len(accepted)
width, height = columns*4, rows*4
header = bytearray([0x13, 0xab, 0xa1, 0x5c, 4, 4, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0])
header[7:10] = width.to_bytes(3, 'little')
header[10:13] = height.to_bytes(3, 'little')
(out/'gpu-corpus.astc').write_bytes(header+b''.join(accepted+[accepted[-1]]*padding))
process = subprocess.run([str(a.astcenc), '-dh', str(out/'gpu-corpus.astc'), str(out/'gpu-decoded.exr'), '-silent'],
    capture_output=True, text=True, timeout=55)
assert process.returncode == 0, process.stderr
spec = importlib.util.spec_from_file_location('hdr_exr', root/'quasar/scripts/astc-hdr-exr.py')
exr = importlib.util.module_from_spec(spec)
spec.loader.exec_module(exr)
decoded, w, h = exr.read_half_rgba(out/'gpu-decoded.exr')
assert (w, h) == (width, height)
peak = 0.0
for pos in range(0, len(decoded), 8):
    rgb_a = struct.unpack_from('<eeee', decoded, pos)
    assert all(math.isfinite(v) and v >= 0 for v in rgb_a) and rgb_a[3] == 1.0
    peak = max(peak, *rgb_a[:3])
assert peak == 65504
result = {'status': 'PASS', 'scope': 'Encoder correctness and native-sampling diagnostic, not a game feature.',
    'encoder_gpu_tested': True, 'gpu_cases': len(actual)//32, 'gpu_output_matches_host': True,
    'independent_arm_decoded_gpu_blocks': len(accepted), 'padding_blocks': padding, 'decoded_peak': peak,
    'native_hdr_sampling_validated': False, 'integrated_driver': False, 'games_tested': False,
    'quality_suitable_for_general_use': False, 'game_logs_collected': False, 'raw_device_logs_collected': False,
    'thermal_stop_enabled': False, 'battery_stop_enabled': False, 'sampling_diagnostics': diagnostics,
    'compute_before': compute['before'], 'compute_after': compute['after'],
    'host_result_sha256': sha((a.host/'results.json').read_bytes()),
    'compute_record_sha256': sha(a.compute.read_bytes()), 'descriptor_record_sha256': sha(a.descriptor.read_bytes()),
    'actual_gpu_bytes_sha256': sha(actual), 'encoder_spirv_sha256': sha((a.host/'encoder.spv').read_bytes()),
    'oracle_sha256': sha(a.astcenc.read_bytes()), 'probe_sha256': sha(a.probe.read_bytes()),
    'verifier_lf_sha256': sha(Path(__file__).read_bytes().replace(b'\r\n', b'\n'))}
(out/'results.json').write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8', newline='\n')
print(json.dumps({'status': result['status'], 'gpu_cases': result['gpu_cases'],
    'arm_gpu_blocks': len(accepted), 'native_hdr_sampling_validated': False, 'integrated_driver': False}))
