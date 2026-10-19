"""Evaluate run-spiderman-alias-controls.sh logs against the expected behaviour of each case."""
import argparse
import json
from pathlib import Path
import re

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('controls', type=Path)
p.add_argument('--baseline-mode2', type=Path, required=True,
               help='non-alias BC7->BC3 logs from the previous driver, named <fmt>-<scene>.log')
p.add_argument('--json', type=Path)
a = p.parse_args()

def parse(path):
    text = path.read_text(errors='replace')
    exit_code = re.search(r'exit=(\d+)', text)
    rows = [dict(re.findall(r'(\w+)=(\S+)', line)) for line in text.splitlines()
            if line.startswith(('bcn_pattern=', 'bcn_channels=', 'bcn_state='))]
    return (int(exit_code[1]) if exit_code else None), rows, text

def comparable(text):
    keep = [re.sub(r' (gpu_tested|api|dispatches)=\S+', '', line) for line in text.splitlines()
            if line.startswith(('bcn_pattern=', 'bcn_channels=', 'bcn_state='))]
    return keep

results, failures = [], []
for log in sorted(a.controls.glob('*.log')):
    name = log.stem
    group, fmt, scene = name.split('-', 2) if name.count('-') >= 2 else (name, '', '')
    if name.startswith(('astc3d-off', 'mode2-eac', 'mode2-bc5')):
        group = name.rsplit('-', 2)[0]
        fmt, scene = name.rsplit('-', 2)[1:]
    code, rows, text = parse(log)
    verdict, note = 'PASS', ''
    channels = [r for r in rows if 'bcn_channels' in r]
    astc_case = (group == 'default' and fmt == 'bc5') or group == 'mode2'
    if code is None:
        verdict, note = 'FAIL', 'no exit code (device or harness failure)'
    elif code == 2:
        verdict, note = 'UNSUPPORTED', 'scene not supported by the harness'
    elif any(int(r.get('guard_violations', '0')) for r in rows):
        verdict, note = 'FAIL', 'guard violation'
    elif scene == 'state':
        if code or not any(r.get('bcn_state') == 'PASS' for r in rows):
            verdict, note = 'FAIL', 'state test'
    elif astc_case:
        constant, lossy = ([0, 3], [1, 2]) if scene == 'swizzle' else ([2, 3], [0, 1])
        if not channels:
            verdict, note = 'FAIL', 'missing channel statistics'
        for c in channels:
            worst = [int(x) for x in c['max'].split(',')]
            if any(worst[i] for i in constant) or max(worst[i] for i in lossy) > 64:
                verdict, note = 'FAIL', 'ASTC bounds ' + c['max']
            else:
                note = 'ASTC max ' + c['max']
    elif group == 'default' and fmt == 'bc4':
        if any(int(r.get('max_delta', '0')) > 2 for r in rows if 'bcn_pattern' in r):
            verdict, note = 'FAIL', 'BC4 carrier over two levels'
    elif group == 'alias':
        reference = a.baseline_mode2 / f'{fmt}-{scene}.log'
        if not reference.exists():
            verdict, note = 'NO_REFERENCE', ''
        elif comparable(text) == comparable(reference.read_text(errors='replace')):
            note = 'identical to non-alias BC3 storage'
        elif scene == 'blockcopy':
            verdict, note = 'KNOWN_LIMIT', 'raw block readback returns BC3 carrier blocks'
        else:
            verdict, note = 'FAIL', 'differs from non-alias BC3 storage'
    elif group in ('rgb9e5', 'mode2-eac'):
        note = 'lossy, recorded: ' + ' '.join(c.get('max', '') for c in channels)
    elif code:
        verdict, note = 'FAIL', 'expected exact'
    results.append({'case': name, 'exit': code, 'verdict': verdict, 'note': note})
    if verdict == 'FAIL':
        failures.append(name)

def counters(path):
    return dict(re.findall(r'"(G[A-Z]{2}_S)":"(\d+)"', path.read_text(errors='replace')))
before, after = counters(a.controls / 'before.txt'), counters(a.controls / 'after.txt')
summary = {'cases': len(results), 'failures': failures,
           'verdicts': {v: sum(r['verdict'] == v for r in results) for v in sorted({r['verdict'] for r in results})},
           'gpu_fault_counters_before': before, 'gpu_fault_counters_after': after,
           'gpu_fault_counters_unchanged': before == after and len(before) == 6,
           'candidate_sha256': (a.controls / 'before.txt').read_text(errors='replace').split()[0]}
for r in results:
    print(f"{r['verdict']:12} {r['case']:32} {r['note']}")
print(json.dumps(summary, indent=1))
if a.json:
    a.json.write_text(json.dumps({'summary': summary, 'results': results}, indent=1) + '\n')
