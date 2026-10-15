"""Generate the userspace MGFX2 address translation from Samsung kernel facts."""
import argparse
import hashlib
import json
from pathlib import Path
import re


def addresses(path):
    text = path.read_text()
    indices = dict(re.findall(r'^#define\s+mm(\w+)_BASE_IDX\s+(\d+)\s*$', text, re.M))
    segments = {0: 0x1260, 1: 0xa000}
    return {name: segments[int(indices[name])] + int(value, 16)
            for name, value in re.findall(r'^#define\s+mm(\w+)\s+(0x[0-9a-fA-F]+)\s*$', text, re.M)
            if name in indices and int(indices[name]) in segments}


def generate(headers):
    inputs = [headers / n for n in ('gc_10_4_0_offset.h', 'gc_10_4_0_offset_m2.h')]
    original, target = map(addresses, inputs)
    spaces = [(0xa000, 0xa400), (0x2c00, 0x3000), (0xc000, 0xc400)]
    records = []
    ranges = []
    names = []
    for space, (low, high) in enumerate(spaces):
        pairs = {}
        for name, address in original.items():
            dest = target.get(name, address)
            if low <= address < high and low <= dest < high and address != dest:
                key = address - low
                if key in pairs and pairs[key][0] != dest - low:
                    raise ValueError('Conflicting aliases: ' + name)
                pairs[key] = (dest - low, name)
        begin = len(records)
        for address, (dest, name) in sorted(pairs.items()):
            names.append({'space': space, 'register': name, 'source': address, 'target': dest})
            if len(records) > begin and records[-1][1] + 1 == address and records[-1][2] + address - records[-1][0] == dest:
                records[-1][1] = address
            else:
                records.append([address, address, dest])
        ranges.append((begin, len(records)))
    out = ['/* SPDX-License-Identifier: MIT */', '#ifndef QUASAR_REGISTER_MAP_H',
           '#define QUASAR_REGISTER_MAP_H', '#include <stdint.h>',
           'enum quasar_register_space { QUASAR_REGISTER_CONTEXT, QUASAR_REGISTER_SHADER, QUASAR_REGISTER_USER };',
           'static inline uint32_t', 'quasar_register_translate(unsigned space, uint32_t address)', '{',
           '   static const struct { uint16_t first, last, target; } spans[] = {']
    out += [f'      {{0x{a:03x}, 0x{b:03x}, 0x{c:03x}}},' for a, b, c in records]
    out += ['   };', '   static const uint16_t bounds[3][2] = {']
    out += [f'      {{{a}, {b}}},' for a, b in ranges]
    out += ['   };', '   if (space >= 3 || address >= 0x400)', '      return address;',
            '   unsigned low = bounds[space][0], high = bounds[space][1];',
            '   while (low < high) {', '      unsigned middle = low + (high - low) / 2;',
            '      if (address < spans[middle].first)', '         high = middle;',
            '      else if (address > spans[middle].last)', '         low = middle + 1;',
            '      else', '         return spans[middle].target + address - spans[middle].first;',
            '   }', '   return address;', '}', '#endif', '']
    report = {'status': 'GENERATED', 'source': 'Samsung SM-S926B kernel gc base and m2 address headers',
              'inputs': {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in inputs},
              'mapped_registers': len(names), 'spans': len(records), 'registers': names,
              'scope': 'context, shader and userspace uconfig first 1024 dwords; cross-space registers handled at emission'}
    return '\n'.join(out), report


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('kernel_headers', type=Path)
    p.add_argument('output', type=Path)
    p.add_argument('report', type=Path)
    a = p.parse_args()
    header, report = generate(a.kernel_headers)
    a.output.parent.mkdir(parents=True, exist_ok=True)
    a.output.write_bytes(header.encode())
    a.report.parent.mkdir(parents=True, exist_ok=True)
    a.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f"register_map=GENERATED registers={report['mapped_registers']} spans={report['spans']}")
