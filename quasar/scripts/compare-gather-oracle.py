import argparse
import hashlib
import json
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument('--material', type=Path, required=True)
parser.add_argument('--nearest', type=Path, required=True)
args = parser.parse_args()
records = []
width, height = 257, 129
for name in ['bc1', 'bc1s', 'bc1rgb', 'bc1rgbs', 'bc2', 'bc2s', 'bc3', 'bc3s']:
    source_path = args.nearest / (name + '-padded.rgba')
    source = source_path.read_bytes()
    assert len(source) == width * height * 4
    for variant, channel in [('gather-r', 0), ('gather-g', 1), ('gather-b', 2), ('gather-a', 3), ('gather-swizzle', 3)]:
        expected = bytearray()
        for y in range(height):
            for x in range(width):
                for dx, dy in [(0, 1), (1, 1), (1, 0), (0, 0)]:
                    index = (min(height-1, y+dy) * width + min(width-1, x+dx)) * 4 + channel
                    expected.append(source[index])
        for profile in ['stock', 'quasar']:
            path = args.material / f'native-{profile}' / f'{name}-{variant}.rgba'
            if not path.is_file():
                continue
            actual = path.read_bytes()
            assert len(expected) == len(actual)
            errors = [abs(a-b) for a, b in zip(actual, expected)]
            records.append({'case': f'{profile}/{name}-{variant}', 'max_error': max(errors),
                            'components_over_2': sum(e > 2 for e in errors),
                            'source_sha256': hashlib.sha256(source).hexdigest()})
result = {'scope': 'Gather at positive fractional offsets, away from selection boundaries',
          'rule': 'Vulkan linear footprint; order (i0,j1),(i1,j1),(i1,j0),(i0,j0)',
          'count': len(records), 'records': records}
(args.material / 'gather-oracle.json').write_text(json.dumps(result, indent=2) + '\n')
for profile in ['stock', 'quasar']:
    selected = [r for r in records if r['case'].startswith(profile + '/')]
    print(json.dumps({'profile': profile, 'count': len(selected),
                      'max_error': max((r['max_error'] for r in selected), default=None),
                      'components_over_2': sum(r['components_over_2'] for r in selected)}))
