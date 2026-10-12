import argparse
import json
import re
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument('--mesa', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
source = (args.mesa / 'src/util/format/texcompress_bptc_tmp.h').read_text()
table = source.split('partition_table1[N_PARTITIONS] = {', 1)[1].split('};', 1)[0]
bc7 = [int(value, 16) for value in re.findall(r'0x([0-9a-fA-F]+)U', table)]
assert len(bc7) == 64


def partition_mask(seed):
    value = seed + 1024
    value ^= value >> 15
    value = value * 0xeede0891 & 0xffffffff
    value ^= value >> 5
    value = (value + (value << 16)) & 0xffffffff
    value ^= value >> 7
    value ^= value >> 3
    value = (value ^ (value << 6)) & 0xffffffff
    value ^= value >> 17
    shifts = (4 if seed & 2 else 5, 5) if seed & 1 else (5, 4 if seed & 2 else 5)
    coefficients = [((value >> (4 * i)) & 15) ** 2 >> shifts[i & 1] for i in range(4)]
    mask = 0
    for i in range(16):
        x, y = (i % 4) * 2, (i // 4) * 2
        a = (coefficients[0] * x + coefficients[1] * y + (value >> 14)) & 63
        b = (coefficients[2] * x + coefficients[3] * y + (value >> 10)) & 63
        mask |= int(b > a) << i
    return mask


patterns = {}
for seed in range(1024):
    mask = partition_mask(seed)
    if mask in (0, 65535):
        continue
    canonical = mask ^ (65535 if mask & 1 else 0)
    patterns.setdefault(canonical, (seed, mask))
records = []
packed = []
for index, pattern in enumerate(bc7):
    mask = sum(((pattern >> (2 * i)) & 1) << i for i in range(16))
    ranked = sorted(((mask ^ candidate).bit_count(), seed, raw) for candidate, (seed, raw) in patterns.items())
    candidates = ranked[:2]
    for distance, seed, raw in candidates:
        packed.append(seed | raw << 10)
    records.append(dict(bc7_partition=index, bc7_mask=mask,
                        candidates=[dict(mismatch=d, seed=s, mask=m) for d, s, m in candidates]))
args.output.mkdir(parents=True, exist_ok=True)
(args.output / 'partitions.json').write_text(json.dumps(dict(
    algorithm_source='https://github.com/ARM-software/astc-encoder/blob/main/Source/astcenc_partition_tables.cpp',
    exact_matches=sum(r['candidates'][0]['mismatch'] == 0 for r in records), records=records), indent=2) + '\n')
text = 'ASTC_TABLE_BEGIN(astc_bc7_partitions, 128)\n'
text += ',\n'.join('   ' + ','.join(f'0x{x:08x}u' for x in packed[i:i + 8]) for i in range(0, 128, 8)) + '\n'
text += 'ASTC_TABLE_END;\n'
(args.output / 'partitions.inc').write_text(text, newline='\n')
print('exact_matches', sum(r['candidates'][0]['mismatch'] == 0 for r in records))
