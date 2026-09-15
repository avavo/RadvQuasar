"""Read-only capture comparison; creates a fresh review directory, never submits."""
import argparse
import hashlib
import itertools
import json
import re
import subprocess
import sys
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('--output', type=Path, required=True)
p.add_argument('--folders', nargs=3, help='Three device report directories, in comparison order')
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
device = root / 'data/devices/SM-S926B'
folders = a.folders or ['2026-09-08-ssboread-reference-01', '2026-09-08-three-steps-01',
                       '2026-09-08-index2-reference-01']
a.output.mkdir(parents=True, exist_ok=False)
sha = lambda data: hashlib.sha256(data).hexdigest()
datasets = []
for index, folder in enumerate(folders):
    directory = device / folder
    raw = (directory / 'reference.log').read_bytes()
    log = raw.decode('utf-8-sig')
    maps = {f.name: f.read_bytes() for f in sorted((directory / 'capture').glob('*.bin'))}
    ibs = []
    for address, size in re.findall(r'IB va=([0-9a-f]+) bytes=(\d+)', log):
        address, size = int(address, 16), int(size)
        for name, data in maps.items():
            base = int(re.search(r'-va([0-9a-f]+)\.bin', name)[1], 16)
            if base <= address and address+size <= base+len(data):
                ibs.append({'va': hex(address), 'size': size, 'file': name,
                            'bytes': data[address-base:address-base+size].hex()})
                break
        else:
            raise RuntimeError('IB not captured')
    decoded = subprocess.run([sys.executable, str(root / 'quasar/tools/decode-reference.py'),
                              str(directory / 'reference.log'), str(directory / 'capture')],
                             capture_output=True, check=True)
    (a.output / f'index{index}-ib.txt').write_bytes(decoded.stdout)
    datasets.append((maps, ibs, log))
    manifest = {'source': str(directory), 'log_sha256': sha(raw),
                'files': {name: {'size': len(data), 'sha256': sha(data)} for name, data in maps.items()},
                'ibs': ibs, 'state_lines': [s for s in log.splitlines() if s.startswith(
                    ('IB ', 'map=', 'capture_cs=', 'chunk=', 'chunk_data[', 'va_operation=', 'ssbo_', 'readback='))]}
    (a.output / f'index{index}-manifest.json').write_text(json.dumps(manifest, indent=2))

summary = []
for x, y in itertools.combinations(range(3), 2):
    left, left_ib, left_log = datasets[x]
    right, right_ib, right_log = datasets[y]
    detail = {'pair': [x, y], 'only_left': sorted(left.keys()-right.keys()),
              'only_right': sorted(right.keys()-left.keys()), 'files': {}, 'ibs_equal': left_ib == right_ib}
    for name in sorted(left.keys() & right.keys()):
        before, after = left[name], right[name]
        offsets = [i for i in range(min(len(before), len(after))) if before[i] != after[i]]
        dwords = sorted({i//4*4 for i in offsets})
        detail['files'][name] = {'sizes': [len(before), len(after)], 'changed_bytes': len(offsets),
            'byte_offsets': offsets, 'changed_dwords': len(dwords),
            'dwords': [{'offset': hex(i), 'before': before[i:i+4].hex(), 'after': after[i:i+4].hex()} for i in dwords]}
    (a.output / f'diff-{x}-{y}.json').write_text(json.dumps(detail, indent=2))
    summary.append({'pair': [x, y], 'ibs_equal': detail['ibs_equal'], 'missing_files': detail['only_left']+detail['only_right'],
                    'changed_files': {name: {'bytes': d['changed_bytes'], 'dwords': d['changed_dwords'],
                                             'first': d['dwords'][:8]} for name, d in detail['files'].items() if d['changed_bytes']}})
(a.output / 'summary.json').write_text(json.dumps(summary, indent=2))
print(json.dumps(summary, indent=2))
