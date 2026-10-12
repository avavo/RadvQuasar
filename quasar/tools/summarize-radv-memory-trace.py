"""Summarize opt-in RADV resource requirements and backing allocations.

Image sizes are logical requirements, not a physical-RAM measurement: aliases
and unbound cached images can make them differ from live backing allocations.
"""
import argparse
from collections import defaultdict
import json
from pathlib import Path
import re

parser = argparse.ArgumentParser()
parser.add_argument('trace', type=Path)
parser.add_argument('--vulkan-header', type=Path)
args = parser.parse_args()
names = {}
if args.vulkan_header:
    names = {int(value): name for name, value in re.findall(
        r'^\s*(VK_FORMAT_\w+)\s*=\s*(-?\d+)', args.vulkan_header.read_text(), re.M)}
images, allocations = {}, {}
events = defaultdict(int)
errors = []
peak_images = peak_allocations = 0
image_bytes = allocation_bytes = 0
for lineno, line in enumerate(args.trace.read_text().splitlines(), 1):
    fields = dict(re.findall(r'(\w+)=([^\s]+)', line))
    kind = line.split(' ', 1)[0]
    events[kind] += 1
    if kind == 'begin':
        continue
    elif kind == 'create':
        key = fields['image']
        if key in images:
            errors.append(f'line {lineno}: duplicate live image {key}')
        images[key] = fields
        image_bytes += int(fields['size'])
        peak_images = max(peak_images, image_bytes)
    elif kind == 'destroy':
        item = images.pop(fields['image'], None)
        if item is None:
            errors.append(f'line {lineno}: unknown image destroy')
        else:
            image_bytes -= int(item['size'])
    elif kind == 'allocate':
        key = fields['memory']
        if key in allocations:
            errors.append(f'line {lineno}: duplicate live allocation {key}')
        allocations[key] = fields
        allocation_bytes += int(fields['bo_size'])
        peak_allocations = max(peak_allocations, allocation_bytes)
    elif kind == 'free':
        item = allocations.pop(fields['memory'], None)
        if item is None:
            errors.append(f'line {lineno}: unknown memory free')
        else:
            allocation_bytes -= int(item['bo_size'])
    else:
        errors.append(f'line {lineno}: unknown event {kind}')
by_format = defaultdict(lambda: defaultdict(int))
for item in images.values():
    row = by_format[int(item['format'])]
    row['images'] += 1
    for key in ('size', 'p0', 'p1'):
        row[key] += int(item[key])
rows = [dict(format=key, name=names.get(key, str(key)), **value) for key, value in by_format.items()]
rows.sort(key=lambda row: row['size'], reverse=True)
print(json.dumps(dict(
    events=dict(events), errors=errors, live_images=len(images),
    image_requirements_bytes=image_bytes, peak_image_requirements_bytes=peak_images,
    live_backing_allocations=len(allocations), backing_bytes=allocation_bytes,
    peak_backing_bytes=peak_allocations, formats=rows,
), indent=2))
