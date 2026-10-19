"""Summarize a RADV_XCLIPSE_MEMORY_TRACE log: live device memory and image bytes per VkFormat.

Reports the point of peak live allocation and the end of the log. Emulated formats (planes=2)
are split into the stored compressed plane (p0) and the decoded plane (p1).
"""
import argparse
from collections import defaultdict
import json
import re

FORMATS = {
    37: 'R8G8B8A8_UNORM', 43: 'R8G8B8A8_SRGB', 44: 'B8G8R8A8_UNORM', 50: 'B8G8R8A8_SRGB',
    64: 'A2B10G10R10_UNORM', 76: 'R16_SFLOAT', 83: 'R16G16_SFLOAT', 91: 'R16G16B16A16_UNORM',
    97: 'R16G16B16A16_SFLOAT', 98: 'R32_UINT', 100: 'R32_SFLOAT', 103: 'R32G32_SFLOAT',
    109: 'R32G32B32A32_SFLOAT', 122: 'B10G11R11_UFLOAT', 123: 'E5B9G9R9_UFLOAT', 124: 'D16_UNORM',
    126: 'D32_SFLOAT', 129: 'D24_UNORM_S8_UINT', 130: 'D32_SFLOAT_S8_UINT', 9: 'R8_UNORM',
    16: 'R8G8_UNORM',
    131: 'BC1_RGB_UNORM', 132: 'BC1_RGB_SRGB', 133: 'BC1_RGBA_UNORM', 134: 'BC1_RGBA_SRGB',
    135: 'BC2_UNORM', 136: 'BC2_SRGB', 137: 'BC3_UNORM', 138: 'BC3_SRGB', 139: 'BC4_UNORM',
    140: 'BC4_SNORM', 141: 'BC5_UNORM', 142: 'BC5_SNORM', 143: 'BC6H_UFLOAT', 144: 'BC6H_SFLOAT',
    145: 'BC7_UNORM', 146: 'BC7_SRGB', 157: 'ASTC_4x4_UNORM', 158: 'ASTC_4x4_SRGB',
}
IMAGE = re.compile(r'create image=(\S+) format=(\d+) extent=(\d+)x(\d+)x(\d+) mips=(\d+) layers=(\d+) '
                   r'size=(\d+) planes=(\d+) p0=(\d+) p1=(\d+) target=(\d+)')
ALLOC = re.compile(r'allocate memory=(\S+) size=(\d+) bo_size=(\d+) type=(\d+) dedicated_image=(\S+)')

def name(fmt):
    return FORMATS.get(fmt, 'fmt%d' % fmt)

def memory_classes(memory):
    classes = defaultdict(lambda: [0, 0])
    for size, mem_type, dedicated in memory.values():
        bucket = '>=256M' if size >= 256 << 20 else '>=64M' if size >= 64 << 20 else '>=4M' if size >= 4 << 20 else '<4M'
        key = 'type%d %s %s' % (mem_type, 'dedicated' if dedicated else 'heap', bucket)
        classes[key][0] += 1
        classes[key][1] += size
    return [{'class': k, 'count': v[0], 'mib': round(v[1] / 2**20, 1)}
            for k, v in sorted(classes.items(), key=lambda item: -item[1][1])]

def snapshot(images, memory):
    by_format = defaultdict(lambda: {'count': 0, 'bytes': 0, 'stored': 0, 'decoded': 0})
    for fmt, size, planes, p0, p1, target in images.values():
        entry = by_format[name(fmt) + ('->' + name(target) if planes > 1 else '')]
        entry['count'] += 1
        entry['bytes'] += size
        if planes > 1:
            entry['stored'] += p0
            entry['decoded'] += p1
    rows = sorted(by_format.items(), key=lambda item: -item[1]['bytes'])
    return {
        'live_memory_mib': round(sum(v[0] for v in memory.values()) / 2**20, 1),
        'live_memory_objects': len(memory),
        'live_image_mib': round(sum(v[1] for v in images.values()) / 2**20, 1),
        'emulated_stored_mib': round(sum(v[3] for v in images.values() if v[2] > 1) / 2**20, 1),
        'emulated_decoded_mib': round(sum(v[4] for v in images.values() if v[2] > 1) / 2**20, 1),
        'formats': [{'format': k, 'count': v['count'], 'mib': round(v['bytes'] / 2**20, 1),
                     'stored_mib': round(v['stored'] / 2**20, 1),
                     'decoded_mib': round(v['decoded'] / 2**20, 1)} for k, v in rows[:25]],
        'memory_classes': memory_classes(memory),
    }

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('log')
p.add_argument('--json')
a = p.parse_args()
images, memory = {}, {}
peak, peak_line, line_no = None, 0, 0
peak_total = -1
with open(a.log, errors='replace') as f:
    for line_no, line in enumerate(f, 1):
        m = IMAGE.search(line)
        if m:
            fmt, size, planes, p0, p1, target = (int(m.group(i)) for i in (2, 8, 9, 10, 11, 12))
            images[m.group(1)] = (fmt, size, planes, p0, p1, target)
            continue
        if line.startswith('destroy image='):
            images.pop(line.split('=', 1)[1].strip(), None)
            continue
        m = ALLOC.search(line)
        if m:
            memory[m.group(1)] = (int(m.group(3)), int(m.group(4)), m.group(5) != '0x0')
            total = sum(v[0] for v in memory.values()) if len(memory) % 64 == 0 else None
            if total is not None and total > peak_total:
                peak_total, peak_line, peak = total, line_no, snapshot(images, memory)
            continue
        if line.startswith('free memory='):
            memory.pop(line.split('=', 1)[1].strip(), None)
result = {'lines': line_no, 'peak_line': peak_line, 'peak': peak, 'end': snapshot(images, memory)}
text = json.dumps(result, indent=1)
if a.json:
    open(a.json, 'w').write(text + '\n')
print(text)
