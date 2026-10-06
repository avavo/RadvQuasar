"""Decode the actual GLSL bit packer with the independent official Arm astcenc."""
import argparse
import json
import struct
import subprocess
from pathlib import Path


def read_tga(path):
    data = path.read_bytes()
    ident, cmap, kind, _, _, _, _, _, width, height, depth, flags = struct.unpack('<BBBHHBHHHHBB', data[:18])
    if cmap or kind not in (2, 10) or depth not in (24, 32):
        raise ValueError('Unsupported TGA encoding')
    channels = depth // 8
    pos = 18 + ident
    pixels = []
    while len(pixels) < width * height:
        count, repeated = 1, False
        if kind == 10:
            control = data[pos]
            pos += 1
            count, repeated = (control & 127) + 1, bool(control & 128)
        for _ in range(1 if repeated else count):
            pixel = data[pos:pos+channels]
            pos += channels
            rgba = (pixel[2], pixel[1], pixel[0], pixel[3] if channels == 4 else 255)
            pixels.extend([rgba] * (count if repeated else 1))
    if not flags & 32:
        pixels = [p for y in reversed(range(height)) for p in pixels[y*width:(y+1)*width]]
    if flags & 16:
        pixels = [p for y in range(height) for p in reversed(pixels[y*width:(y+1)*width])]
    return bytes(c for p in pixels for c in p), width, height


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--zig', type=Path, required=True)
    parser.add_argument('--astcenc', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    args.output.mkdir(parents=True, exist_ok=True)
    executable = args.output.resolve() / 'astc-pack-host.exe'
    subprocess.run([str(args.zig), 'c++', '-std=c++17', '-O2', '-Wall', '-Wextra',
                    '-I', str(args.source / 'src/compiler/glsl'),
                    str(root / 'quasar/tests/astc_pack_host.cpp'), '-o', str(executable)], check=True)
    subprocess.run([str(executable), str(args.output.resolve())], check=True)
    records = []
    for name, tolerance in [('rgb', 2), ('rgba', 4), ('bc4', 1), ('bc5', 1)]:
        subprocess.run([str(args.astcenc), '-dl', str(args.output / f'{name}.astc'),
                        str(args.output / f'{name}.tga'), '-silent'], check=True)
        actual, width, height = read_tga(args.output / f'{name}.tga')
        (args.output / f'{name}.decoded.rgba').write_bytes(actual)
        expected = (args.output / f'{name}.rgba').read_bytes()
        if (width, height, len(actual)) != (64, 128, len(expected)):
            raise ValueError('Unexpected decoder output dimensions')
        errors = [abs(a-b) for a, b in zip(actual, expected)]
        record = {'case': name, 'blocks': 512, 'texels': width*height,
                  'max_error': max(errors), 'mean_absolute_error': sum(errors)/len(errors),
                  'tolerance': tolerance, 'wrong': sum(e > tolerance for e in errors)}
        records.append(record)
        print(json.dumps(record))
    result = {'status': 'PASS' if not any(r['wrong'] for r in records) else 'FAIL',
              'scope': 'Host bitstream syntax, endpoint quantization and independent weights; not GPU or BC7 quality',
              'gpu_tested': False, 'records': records}
    quality = []
    for name in ('quality_bc4', 'quality_bc5', 'quality_bc7_rgb', 'quality_bc7_rgba'):
        subprocess.run([str(args.astcenc), '-dl', str(args.output / f'{name}.astc'),
                        str(args.output / f'{name}.tga'), '-silent'], check=True)
        actual, _, _ = read_tga(args.output / f'{name}.tga')
        (args.output / f'{name}.decoded.rgba').write_bytes(actual)
        expected = (args.output / f'{name}.rgba').read_bytes()
        errors = [abs(a-b) for a, b in zip(actual, expected)]
        constant_errors = errors[:64*64*4]
        if max(constant_errors) > 4:
            raise ValueError('Constant-colour encoder regression')
        entry = {'case': name, 'blocks': 512, 'max_error': max(errors),
                 'mean_absolute_error': sum(errors)/len(errors),
                 'constant_max_error': max(constant_errors),
                 'quality_accepted': False}
        quality.append(entry)
        print(json.dumps(entry))
    result['quality_corpus'] = quality
    (args.output / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    if result['status'] != 'PASS':
        raise SystemExit(1)


if __name__ == '__main__':
    main()
