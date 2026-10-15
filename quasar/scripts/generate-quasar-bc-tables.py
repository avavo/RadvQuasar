"""Extract standard BPTC mode and partition data from the pinned Mesa CPU decoder."""
import argparse
import ast
import hashlib
import json
from pathlib import Path
import re


def initializer(text, name):
    clean = re.sub(r'/\*.*?\*/|//[^\n]*', '', text, flags=re.S)
    start = re.search(r'\b' + re.escape(name) + r'\s*\[[^=]*=\s*\{', clean).end() - 1
    level, end = 1, start + 1
    while level:
        level += (clean[end] == '{') - (clean[end] == '}')
        end += 1
    value = clean[start:end].replace('{', '[').replace('}', ']')
    value = re.sub(r'\btrue\b', 'True', value)
    value = re.sub(r'\bfalse\b', 'False', value)
    value = re.sub(r'\b(0x[0-9a-fA-F]+|[0-9]+)[uUlL]+\b', r'\1', value)
    return ast.literal_eval(value)


def generate(path):
    text = path.read_text()
    tables = { 'qbc_partition_two': initializer(text, 'partition_table1'),
               'qbc_partition_three': initializer(text, 'partition_table2') }
    anchors = initializer(text, 'anchor_indices')
    for i, values in enumerate(anchors):
        tables['qbc_anchor_' + str(i)] = values
    modes7 = initializer(text, 'bptc_unorm_modes')
    tables['qbc_mode7'] = [int(v) for m in modes7 for v in
                          (m[0], m[1], m[4], m[5], 1 if m[6] else 2 if m[7] else 0,
                           m[8], m[9], int(m[2]) | (int(m[3]) << 1))]
    fields, modes6 = [], []
    for mode in initializer(text, 'bptc_float_modes'):
        first = len(fields) // 4
        if len(mode) == 1:
            modes6.extend([1, 0, 0, 0, 0, 0, 0, 0, first, first])
            continue
        for field in mode[6]:
            if field[0] < 0:
                break
            endpoint, channel, offset, bits, reverse = field
            fields.extend((endpoint * 3 + channel, offset, bits, int(reverse)))
        modes6.extend([int(mode[0]), int(mode[1]), mode[2], mode[3], mode[4], *mode[5], first, len(fields) // 4])
    tables['qbc_mode6'] = modes6
    tables['qbc_fields6'] = fields
    tables['qbc_weights'] = [0, 21, 43, 64, 0, 9, 18, 27, 37, 46, 55, 64,
                            0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64]
    output = text[:text.index('/*\n * Included by')]
    output += '\n#ifndef QUASAR_BC_TABLES_H\n#define QUASAR_BC_TABLES_H\n'
    for name, values in tables.items():
        output += f'QBC_TABLE({name}, {len(values)})\n'
        for i in range(0, len(values), 12):
            output += '   ' + ', '.join(f'{int(v)}u' for v in values[i:i+12]) + (',' if i+12 < len(values) else '') + '\n'
        output += 'QBC_TABLE_END;\n'
    output += '#endif\n'
    return output, {'source_sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
                    'tables': {name: len(values) for name, values in tables.items()},
                    'source': 'Mesa upstream texcompress_bptc_tmp.h; Intel MIT notice preserved'}


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('mesa_header', type=Path)
    p.add_argument('output', type=Path)
    p.add_argument('report', type=Path)
    a = p.parse_args()
    data, report = generate(a.mesa_header)
    a.output.parent.mkdir(parents=True, exist_ok=True)
    a.output.write_bytes(data.encode())
    a.report.parent.mkdir(parents=True, exist_ok=True)
    a.report.write_text(json.dumps(report, indent=2) + '\n')
    print('bc_tables=GENERATED')
