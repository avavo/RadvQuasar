"""Classify tex_bc's newly populated cells without replacing its old reference."""
import argparse
import json
import re
from pathlib import Path

FORMATS = ('BC1RGB', 'BC1', 'BC2', 'BC3', 'BC4', 'BC4S', 'BC5', 'BC6H', 'BC7', 'BC7S')


def compare(before, after, before_log, after_log):
    if len(before) != 256 * 96 * 4 or len(after) != len(before):
        raise ValueError('tex_bc readback size mismatch')
    old = dict(re.findall(r'CAP fmt=(\S+) sampled=(\d)', before_log))
    new = dict(re.findall(r'CAP fmt=(\S+) sampled=(\d)', after_log))
    if any(old.get(fmt) != ('1' if i < 4 else '0') or new.get(fmt) != '1'
           for i, fmt in enumerate(FORMATS)):
        raise ValueError('expected exactly six newly supported formats; refusing classification')
    preserved_wrong = expanded_changed = 0
    changed_cells = set()
    for pixel in range(256 * 96):
        x, y = pixel % 256, pixel // 256
        cell = (y // 32) * 8 + x // 32
        diff = before[pixel * 4:pixel * 4 + 4] != after[pixel * 4:pixel * 4 + 4]
        expanded = cell < 20 and cell % 10 >= 4
        if diff and expanded:
            expanded_changed += 1
            changed_cells.add(cell)
        elif diff:
            preserved_wrong += 1
    return {'status': 'PASS' if preserved_wrong == 0 else 'FAIL',
            'preserved_wrong': preserved_wrong, 'expanded_changed_pixels': expanded_changed,
            'expanded_changed_cells': sorted(changed_cells), 'native_cells_checked': 8,
            'expanded_pixels_oracle': 'NOT_CHECKED_HERE_USE_BCN_PATTERN_MATRIX',
            'historical_reference_overwritten': False}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path)
    parser.add_argument('after', type=Path)
    parser.add_argument('before_log', type=Path)
    parser.add_argument('after_log', type=Path)
    args = parser.parse_args()
    result = compare(args.before.read_bytes(), args.after.read_bytes(),
                     args.before_log.read_text(), args.after_log.read_text())
    print(json.dumps(result, indent=2))
    raise SystemExit(result['status'] != 'PASS')
