import argparse
import json
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw
import texture2ddecoder

parser = argparse.ArgumentParser()
parser.add_argument('--samples', type=Path, required=True)
args = parser.parse_args()
manifest = json.loads((args.samples / 'manifest.json').read_text())
records = []
for record in manifest['records']:
    tex = record['tex']
    if tex is None:
        continue
    name = tex['format'].removesuffix('s')
    if name not in ('bc1', 'bc3', 'bc4', 'bc5', 'bc7'):
        continue
    folder = args.samples / record['folder']
    decoded = folder / 'decoded'
    decoded.mkdir(exist_ok=True)
    for mip in tex['mips']:
        blocks = (folder / mip['blocks_file']).read_bytes()
        data = getattr(texture2ddecoder, 'decode_' + name)(blocks, mip['width'], mip['height'])
        image = Image.frombytes('RGBA', (mip['width'], mip['height']), data, 'raw', 'BGRA')
        prefix = f"image{mip['image']}-mip{mip['level']}"
        pixels = np.asarray(image)
        alpha = pixels[:, :, 3]
        image.save(decoded / (prefix + '.png'))
        image.getchannel('A').save(decoded / (prefix + '-alpha.png'))
        rgba = pixels.copy()
        if tex['format'].endswith('s'):
            rgb = rgba[:, :, :3].astype(np.float64) / 255
            linear = np.where(rgb <= 0.04045, rgb / 12.92, ((rgb + .055) / 1.055) ** 2.4)
            rgba[:, :, :3] = np.rint(255 * linear).astype(np.uint8)
        (decoded / (prefix + '-linear.rgba')).write_bytes(rgba.tobytes())
        records.append(dict(folder=record['folder'], format=tex['format'], mip=mip['level'],
            image=mip['image'], size=[mip['width'], mip['height']], alpha_min=int(alpha.min()),
            alpha_max=int(alpha.max()), alpha_zero=int(np.sum(alpha == 0)),
            alpha_opaque=int(np.sum(alpha == 255)), alpha_intermediate=int(np.sum((alpha > 0) & (alpha < 255))),
            alpha_below_half=int(np.sum(alpha < 128)), pixels=int(alpha.size)))
chosen = ['stream-pl0070_hair_albm.tex.34', 'stream-pl0070_hair_atos.tex.34',
          'stream-pl0003_body_albm.tex.34', 'stream-pl0006_body_albm.tex.34',
          'stream-pl0002_jacket_albm.tex.34', 'stream-sm10_001_indoorplant01a_a_albm.tex.34',
          'stream-sm10_010_foliageplant01a_a_albm.tex.34']
sheet = Image.new('RGB', (1000, len(chosen) * 285), '#20242a')
draw = ImageDraw.Draw(sheet)
for row, name in enumerate(chosen):
    file = args.samples / name / 'decoded/image0-mip0.png'
    if not file.exists():
        continue
    original = Image.open(file)
    rgb = original.convert('RGB')
    rgb.thumbnail((320, 250))
    alpha = original.getchannel('A').resize(rgb.size)
    image = rgb.convert('RGBA')
    image.putalpha(alpha)
    y = row * 285
    draw.text((10, y + 5), name, fill='white')
    draw.text((10, y + 20), 'RGB', fill='white')
    draw.text((340, y + 20), 'Alpha', fill='white')
    draw.text((670, y + 20), 'RGBA over checkerboard', fill='white')
    sheet.paste(rgb, (10, y + 35))
    sheet.paste(alpha.convert('RGB'), (340, y + 35))
    checker = Image.new('RGBA', image.size)
    cd = ImageDraw.Draw(checker)
    for cy in range(0, image.height, 12):
        for cx in range(0, image.width, 12):
            cd.rectangle((cx, cy, cx + 11, cy + 11), fill='#707070' if (cx // 12 + cy // 12) % 2 else '#b0b0b0')
    checker.alpha_composite(image)
    sheet.paste(checker.convert('RGB'), (670, y + 35))
sheet.save(args.samples / 'original-channels.png')
(args.samples / 'decoded-statistics.json').write_text(json.dumps(dict(
    decoder='texture2ddecoder 1.0.6 / Perfare BCn, independent of Mesa',
    source='https://github.com/K0lb3/texture2ddecoder', records=records), indent=2) + '\n')
print(f'decoded_mips={len(records)}')
for r in records:
    if r['mip'] == 0 and r['folder'] in chosen:
        print(json.dumps(r))
