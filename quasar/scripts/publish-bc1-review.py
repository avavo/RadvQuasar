"""Publish hash-checked BC1 sampling and private-asset comparisons."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--private', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
sha = lambda data: hashlib.sha256(data).hexdigest()
driver = sha((a.private / 'own-bptc.so').read_bytes())
spec = importlib.util.spec_from_file_location('bc123', Path(__file__).with_name('review-bc123-device.py'))
review = importlib.util.module_from_spec(spec)
spec.loader.exec_module(review)
matrix = []
api_readbacks = {}
capture_build = json.loads((a.private / 'bc1-reference-probe/build-manifest.json').read_text(encoding='utf-8-sig'))
for item in capture_build['inputs']:
    if sha(Path(item['path']).read_bytes()) != item['sha256']:
        raise RuntimeError('BC1 reference probe input changed')
capture_artifacts = {item['name']: item['sha256'] for item in capture_build['outputs']}
for cohort, expected in [('core', 100), ('apis', 16)]:
    folder = a.private / ('bc1-' + cohort)
    path = folder / 'review.json'
    report = json.loads(path.read_bytes())
    if report['result'] != 'PASS' or report['pairs'] != expected or report['skipped'] or report['counters_before'] != report['counters_after'] or report['artifacts_sha256']['vulkan.quasar.so'] != driver:
        raise RuntimeError('Incomplete BC1 cohort: ' + cohort)
    if any(report['artifacts_sha256'].get(name) != digest for name, digest in capture_artifacts.items()):
        raise RuntimeError('BC1 reference probe artifact differs')
    for row in report['details']:
        pixels, sources = [], []
        for side in ['stock', 'quasar']:
            directory = folder / side / row['relative']
            raw = directory / 'execution.json'
            execution = json.loads(raw.read_bytes())
            log = (directory / 'probe.log').read_bytes()
            data = (directory / (row['format'] + '-' + row['variant'] + '.rgba')).read_bytes()
            info = review.inspect_result(log.decode(errors='replace'), data, row['format'], row['variant'], side == 'stock')
            if info != row[side] or execution['counters_before'] != report['counters_before'] or execution['counters_after'] != report['counters_before']:
                raise RuntimeError('BC1 raw evidence differs')
            if execution['battery_pause_c'] != 42 or execution['battery_before_c'] >= 42:
                raise RuntimeError('BC1 battery gate differs')
            pixels.append(data)
            sources.append({'side': side, 'source_record_sha256': sha(raw.read_bytes()), 'source_log_sha256': sha(log),
                            'rgba_sha256': sha(data), 'probe_report': info, 'reference_capture_only': side == 'stock'})
        if not row['exact'] or pixels[0] != pixels[1]: raise RuntimeError('BC1 pixels differ')
        identity = (row['format'], row['variant'])
        digest = sha(pixels[0])
        if identity in api_readbacks and api_readbacks[identity] != digest: raise RuntimeError('BC1 upload APIs differ')
        api_readbacks[identity] = digest
        matrix.append({'cohort': cohort, 'format': row['format'], 'variant': row['variant'], 'api': row['api'],
                       'status': 'PAIRED_EQUAL', 'size': row['quasar']['size'], 'bytes': len(pixels[0]), 'sources': sources})

asset_dir = a.private / 'bc1-assets'
assets = json.loads((asset_dir / 'summary.json').read_bytes())
if assets['status'] != 'PASS' or assets['pairs'] != 14 or assets['driver_sha256'] != driver:
    raise RuntimeError('Incomplete real BC1 assets')
for row in assets['records']:
    values = []
    for source in row['sources']:
        for suffix, key in [('.json', 'record_sha256'), ('.log', 'log_sha256'), ('.rgba', 'rgba_sha256')]:
            data = (asset_dir / (source['name'] + suffix)).read_bytes()
            if sha(data) != source[key]: raise RuntimeError('BC1 asset evidence changed')
            if suffix == '.rgba': values.append(data)
    if len(values) != 3 or any(value != values[0] for value in values[1:]) or row['different_components']:
        raise RuntimeError('BC1 asset pixels differ')
stream_build = json.loads((a.private / 'bc1-stream-probe-final/build.json').read_text(encoding='utf-8-sig'))
stream_shaders = json.loads((a.private / 'bc1-stream-shaders.json').read_bytes())
if any(assets['probe_artifacts_sha256'].get(name) != digest for name, digest in stream_shaders.items()):
    raise RuntimeError('BC1 streaming shader identity differs')
for item in stream_build['inputs']:
    if sha(Path(item['path']).read_bytes()) != item['sha256']:
        raise RuntimeError('BC1 streaming probe input changed')
stream = []
for side, expected_driver in [('baseline', sha((a.private / 'mesa-runtime.so').read_bytes())), ('candidate', driver)]:
    path = a.private / ('bc1-stream-' + side + '.json')
    row = json.loads(path.read_bytes())
    log = path.with_suffix('.log').read_bytes()
    cases = re.findall(rb'^bc1_stream=PASS format=(\d+) interleave=(\d+) updates=8 same_command_buffer=1 waits_between_updates=0 wrong=0 guards=0$', log.replace(b'\r\n', b'\n'), re.M)
    if row['exit'] or row['driver_sha256'] != expected_driver or row['probe_sha256'] != stream_build['binary_sha256'] or row['gpu_before'] != row['gpu_after'] or row['concurrent_faux_before'] or row['concurrent_faux_after']:
        raise RuntimeError('Invalid BC1 streaming execution')
    if len(cases) != 16 or len(set(cases)) != 16 or b'bc1_stream_probe=PASS ' not in log or b'bc1_stream=SKIP ' in log:
        raise RuntimeError('Incomplete BC1 streaming modes')
    stream.append({'side': side, 'driver_sha256': expected_driver, 'probe_sha256': row['probe_sha256'],
                   'cases': 16, 'draws': 128, 'cpu_oracle_wrong_components': 0, 'guards': 0,
                   'waits_between_updates': 0, 'fault_counters_stable': True,
                   'source_record_sha256': sha(path.read_bytes()), 'source_log_sha256': sha(log)})
result = {'status': 'PASS', 'candidate_driver_sha256': driver, 'matrix_pairs': len(matrix), 'real_asset_pairs': assets['pairs'],
          'reference': 'Samsung system Vulkan driver; full byte-for-byte readbacks', 'tolerance_relaxed': False,
          'game_draws_reproduced': False, 'defective_draw_format_confirmed': False, 'bc1_cause_excluded': False,
          'interpretation': 'These BC1 operations and extracted ATOS payloads match Samsung. The actual game bindings, material shader and streaming remain unverified.',
          'source_sha256': {name: sha((root / name).read_bytes()) for name in [
              'quasar/scripts/review-bc123-device.py', 'quasar/scripts/review-bc1-assets.py', 'quasar/tools/vk-bcn-pattern-probe.c',
              'quasar/tools/vk-scenes.c', 'quasar/tests/graphics/scenes/tex-material.frag', 'quasar/tests/test_bc123_review.py',
              'quasar/tools/vk-bc1-stream-probe.c', 'quasar/scripts/build-bc1-stream-probe.ps1',
              'quasar/tests/graphics/scenes/tex.frag', 'quasar/tests/graphics/scenes/fstri.vert',
              'quasar/scripts/build-bc1-reference-probe.ps1']},
          'matrix': matrix, 'assets': assets, 'stream_controls': stream, 'stream_shaders_sha256': stream_shaders,
          'reference_capture': {'artifacts_sha256': capture_artifacts, 'source_transform': capture_build['source_transform']}}
parser_log = (a.private / 'bc1-parser-tests.log').read_bytes()
if b'Ran 7 tests' not in parser_log or not parser_log.rstrip().endswith(b'OK'):
    raise RuntimeError('BC1 verifier checks missing')
result['parser_host_tests'] = {'status': 'PASS', 'cases': 7, 'source_log_sha256': sha(parser_log)}
text = json.dumps(result, indent=2) + '\n'
if re.search(r'[A-Z]:[\\/]|/data/user/|/data/local/|RQCWC', text): raise RuntimeError('Private context in BC1 derivative')
a.output.mkdir(parents=True, exist_ok=True)
(a.output / 'bc1-review.json').write_text(text, encoding='utf-8', newline='\n')
print('BC1_REVIEW_PUBLISHED', len(matrix), assets['pairs'])
