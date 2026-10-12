"""Compile the actual cache-key filter and Mesa Addrlib on Windows with Zig.

No device/GPU is opened. Layout sizes are checked against the recorded r5
source planes before estimating a compact layout; mismatches fail the run.
"""
import argparse
from collections import defaultdict
import json
from pathlib import Path
import re
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument('--mesa', type=Path, required=True)
parser.add_argument('--zig', type=Path, required=True)
parser.add_argument('--out', type=Path, required=True)
parser.add_argument('--trace', type=Path, required=True)
args = parser.parse_args()
args.out.mkdir(parents=True, exist_ok=True)

def build(argv, log_name):
    proc = subprocess.run([str(args.zig), *argv], text=True, capture_output=True)
    (args.out / log_name).write_text(proc.stdout + proc.stderr)
    if proc.returncode:
        raise RuntimeError(f'{log_name}: compiler exit {proc.returncode}')

# Compile the implementation, not a Python copy of its exclusion list.
source = (args.mesa / 'src/amd/vulkan/radv_physical_device.c').read_text()
start = source.index('static bool\nradv_xclipse_knob_is_diagnostic(')
end = source.index('\nstatic int\nradv_xclipse_knob_cmp', start)
filter_source = args.out / 'cache-filter.c'
filter_source.write_text('#include <stdbool.h>\n#include <stdio.h>\n#include <string.h>\n'
                        '#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))\n'
                        + source[start:end]
                        + '\nint main(void) { char s[1024]; while (fgets(s,sizeof(s),stdin)) {'
                        ' s[strcspn(s,"\\n")]=0; printf("%d\\n",radv_xclipse_knob_is_diagnostic(s)); } }\n')
filter_exe = args.out / 'cache-filter.exe'
build(['cc', '-O2', str(filter_source), '-o', str(filter_exe)], 'cache-filter-build.log')
excluded = [
    'RADV_XCLIPSE_MEMORY_TRACE=1', 'RADV_XCLIPSE_MEMORY_TRACE=0',
    'RADV_XCLIPSE_MEMORY_TRACE_FILE=/data/a', 'RADV_XCLIPSE_MEMORY_TRACE_FILE=/data/b',
    'RADV_XCLIPSE_DEPTH_SYNC=1', 'debug.radv_xclipse_depth_sync',
    'RADV_XCLIPSE_HANG_WA=2', 'debug.radv_xclipse_hang_wa',
    'RADV_XCLIPSE_CBFLUSH=meta', 'RADV_XCLIPSE_PERF=1',
    'RADV_XCLIPSE_FORCE_FB_FLUSH=1', 'RADV_XCLIPSE_PS_PARTIAL_FLUSH=1',
]
included = [
    'RADV_XCLIPSE_BC7_ASTC=1', 'RADV_XCLIPSE_BC7_ASTC=0',
    'RADV_XCLIPSE_BC7_COMPACT=1', 'RADV_XCLIPSE_BC7_COMPACT=0',
    'RADV_XCLIPSE_MEMORY_TRACE_FILE_EXTRA=1', 'RADV_XCLIPSE_MEMORY_TRACE_EXTRA=1',
    'RADV_DEBUG=nongg', 'ACO_DEBUG=validateir', 'NIR_DEBUG=print',
    'debug.radv_xclipse_gbcfg', 'RADV_XCLIPSE_MEMORY_TRACE_FILEsuffix=/data/a',
]
entries = excluded + included
proc = subprocess.run([str(filter_exe)], input='\n'.join(entries)+'\n', text=True,
                      capture_output=True, check=True)
actual = list(map(int, proc.stdout.splitlines()))
assert actual == [1]*len(excluded) + [0]*len(included), list(zip(entries,actual))
def key_data(values):
    keep = [v for v in values if not dict(zip(entries, actual))[v]]
    return b''.join(v.encode()+b'\0' for v in sorted(keep))
base = ['RADV_XCLIPSE_BC7_ASTC=1']
assert key_data(base) == key_data(base + excluded)
assert key_data(base) != key_data(['RADV_XCLIPSE_BC7_ASTC=0'])
assert key_data(base) != key_data(base + ['RADV_XCLIPSE_BC7_COMPACT=1'])

addr = args.mesa / 'src/amd/addrlib'
files = re.findall(r"'([^']+\.cpp)'", (addr / 'meson.build').read_text())
includes = [addr / p for p in ('inc','src','src/core','src/chip/gfx9','src/chip/r800',
                             'src/chip/gfx10','src/chip/gfx11','src/chip/gfx12')]
includes += [args.mesa/'include', args.mesa/'src', args.mesa/'src/amd/common']
layout_exe = args.out / 'bc-layout.exe'
dependencies = [Path(__file__).with_name('radv-bc-layout-probe.cpp'),
                *[addr/p for p in files], *addr.rglob('*.h')]
if not layout_exe.exists() or any(p.stat().st_mtime > layout_exe.stat().st_mtime for p in dependencies):
    build(['c++','-O2','-std=c++17','-DADDR_FASTCALL=','-DADDR_ALLOW_SIMD=0',
           '-DDEBUG=0','-DLITTLEENDIAN_CPU',*[f'-I{p}' for p in includes],
           str(Path(__file__).with_name('radv-bc-layout-probe.cpp')),
           *[str(addr/p) for p in files],'-o',str(layout_exe)], 'bc-layout-build.log')

images = {}
for line in args.trace.read_text().splitlines():
    fields = dict(re.findall(r'(\w+)=([^\s]+)',line))
    if line.startswith('create '): images[fields['image']] = fields
    elif line.startswith('destroy '): images.pop(fields['image'],None)
cases = []
for image in images.values():
    fmt = int(image['format'])
    if fmt not in range(139,147) or int(image['planes']) != 2: continue
    w,h,d = map(int,image['extent'].split('x'))
    if d != 1: continue
    cases.append((image,(w,h,int(image['layers']),int(image['mips']),8 if fmt in (139,140) else 16)))
proc = subprocess.run([str(layout_exe)], input=''.join(' '.join(map(str,c))+'\n' for _,c in cases),
                      text=True, capture_output=True, check=True)
rows = proc.stdout.splitlines()
assert len(rows) == len(cases)
by_format = defaultdict(lambda:dict(images=0,original_bytes=0,compact_bytes=0))
bc7_requirements_before = bc7_requirements_after = bc7_cases = 0
for (image,case),line in zip(cases,rows):
    a,b,normal,compact,normal_sw,compact_sw,normal_align,compact_align = map(int,line.split())
    assert a == b == 0, (case,line)
    assert normal == int(image['p0']), (case,line,image['p0'])
    assert compact <= normal, (case,line)
    fmt_row = by_format[image['format']]
    fmt_row['images'] += 1
    fmt_row['original_bytes'] += normal
    fmt_row['compact_bytes'] += compact
    if int(image['format']) in (145,146) and int(image['target']) in (157,158):
        # Same block dimensions and bpe for BC7/ASTC4x4. Include the offset
        # alignment of the second plane, not just a sum of source payloads.
        before = ((normal+normal_align-1)//normal_align)*normal_align + normal
        after = ((compact+compact_align-1)//compact_align)*compact_align + compact
        assert int(image['p1']) == normal and int(image['size']) == before, (case,image)
        assert after <= before
        bc7_requirements_before += before
        bc7_requirements_after += after
        bc7_cases += 1
report = dict(cache_filter_cases=len(entries), cache_key_controls='PASS',
              layout_cases=len(cases), baseline_source_planes='PASS',
              gpu_validation='NOT_RUN', formats=by_format,
              source_plane_saving_bytes=sum(r['original_bytes']-r['compact_bytes'] for r in by_format.values()),
              bc7_compact_cases=bc7_cases,
              bc7_requirements_before=bc7_requirements_before,
              bc7_requirements_after=bc7_requirements_after,
              bc7_requirement_saving_bytes=bc7_requirements_before-bc7_requirements_after)
(args.out/'host-validation.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
