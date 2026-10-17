"""Create original ASTC textures and independent Arm-decoded RGBA references."""
import argparse
import hashlib
import json
from pathlib import Path
import runpy
import struct
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--astcenc', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parents[2]
read_tga = runpy.run_path(str(root / 'quasar/scripts/test-astc-pack.py'))['read_tga']
if args.output.exists():
    raise SystemExit('Choose a fresh fixture directory')
args.output.mkdir(parents=True)
work = args.output / 'source'
work.mkdir()
footprints = [(4, 4), (5, 4), (5, 5), (6, 5), (6, 6), (8, 5), (8, 6),
              (8, 8), (10, 5), (10, 6), (10, 8), (10, 10), (12, 10), (12, 12)]
manifest = {'astcenc_version': subprocess.check_output([str(args.astcenc), '-version'], text=True),
            'astcenc_sha256': hashlib.sha256(args.astcenc.read_bytes()).hexdigest(),
            'source': 'Original procedural RGBA patterns; no game assets',
            'mips': 4, 'layers': 3, 'fixtures': [], 'gpu_tested': False}
for index, (bw, bh) in enumerate(footprints):
    for srgb in [0, 1]:
        fmt = 157 + index * 2 + srgb
        width, height = bw * 7 + 3, bh * 5 + 1
        payload = bytearray(struct.pack('<7I', 0x31435441, fmt, width, height, 4, 3, 12))
        for mip in range(4):
            w, h = max(1, width >> mip), max(1, height >> mip)
            for layer in range(3):
                label = f'{fmt}-{mip}-{layer}'
                source, encoded, decoded = [work / (label + ext) for ext in ['.tga', '.astc', '-decoded.tga']]
                pixels = bytearray()
                for y in range(h):
                    for x in range(w):
                        r = (x * 5 + y * 2 + layer * 67 + mip * 41) & 255
                        g = (y * 7 + x + layer * 37 + mip * 79) & 255
                        b = ((x ^ y) * 11 + layer * 101 + mip * 23) & 255
                        a = [0, 64, 192, 255][((x // 3) ^ (y // 5) ^ layer ^ mip) & 3]
                        pixels.extend((b, g, r, a))
                source.write_bytes(struct.pack('<BBBHHBHHHHBB', 0, 0, 2, 0, 0, 0, 0, 0, w, h, 32, 0x28) + pixels)
                subprocess.run([str(args.astcenc), '-cs' if srgb else '-cl', str(source), str(encoded),
                                f'{bw}x{bh}', '-medium', '-j', '1', '-silent'], check=True, capture_output=True)
                subprocess.run([str(args.astcenc), '-ds' if srgb else '-dl', str(encoded), str(decoded),
                                '-silent'], check=True, capture_output=True)
                rgba, dw, dh = read_tga(decoded)
                astc = encoded.read_bytes()
                if (dw, dh) != (w, h) or astc[:4] != b'\x13\xab\xa1\x5c' or tuple(astc[4:7]) != (bw, bh, 1):
                    raise SystemExit('Unexpected Arm output: ' + label)
                blocks = astc[16:]
                if len(blocks) != ((w + bw - 1) // bw) * ((h + bh - 1) // bh) * 16:
                    raise SystemExit('Unexpected ASTC payload length')
                payload += struct.pack('<6I', mip, layer, w, h, len(blocks), len(rgba)) + blocks + rgba
        name = f'format-{fmt}.bin'
        (args.output / name).write_bytes(payload)
        manifest['fixtures'].append({'path': name, 'format': fmt, 'footprint': [bw, bh],
                                     'srgb': bool(srgb), 'bytes': len(payload),
                                     'sha256': hashlib.sha256(payload).hexdigest()})
        print(f'ASTC fixture={fmt} footprint={bw}x{bh} srgb={srgb} cases=12', flush=True)
(args.output / 'fixtures.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
print('native_astc_fixtures=PASS formats=28 regions=336 independent_decoder=Arm')
