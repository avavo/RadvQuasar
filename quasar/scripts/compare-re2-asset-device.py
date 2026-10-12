import argparse
import importlib.util
import json
import os
import subprocess
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

parser = argparse.ArgumentParser()
parser.add_argument('--root', type=Path, required=True)
parser.add_argument('--host-encoder', type=Path, required=True)
parser.add_argument('--astcenc', type=Path, required=True)
args = parser.parse_args()
args.root = args.root.resolve()
output = args.root / 'asset-comparison'
output.mkdir(exist_ok=False)
spec = importlib.util.spec_from_file_location('astc_pack', Path(__file__).with_name('test-astc-pack.py'))
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
cases = json.loads((args.root / 'asset-cases.json').read_text())
records = []


def metrics(a, b):
    errors = np.abs(a.astype(np.int16) - b.astype(np.int16))
    return dict(max_per_channel=errors.max(axis=(0, 1)).tolist(),
                mean_per_channel=errors.mean(axis=(0, 1)).tolist(),
                channels_over_2=int(np.sum(errors > 2)),
                changed_pixels=int(np.sum(np.any(errors != 0, axis=2))),
                threshold_128_flips=np.sum((a >= 128) != (b >= 128), axis=(0, 1)).tolist())


def display_rgba(pixels, srgb):
    rgb = pixels[:, :, :3].copy()
    if srgb:
        linear = rgb.astype(np.float64) / 255
        gamma = np.where(linear <= .0031308, linear * 12.92, 1.055 * linear ** (1 / 2.4) - .055)
        rgb = np.clip(np.rint(gamma * 255), 0, 255).astype(np.uint8)
    return Image.fromarray(rgb)


for case in cases:
    tag, name = case['tag'], case['format']
    size = (case['height'], case['width'], 4)
    reference = np.frombuffer((args.root / case['collection'] / case['folder'] / 'decoded' /
        f"image0-mip{case['mip']}-linear.rgba").read_bytes(), np.uint8).reshape(size)
    fallback_file = args.root / 'assets-device' / ('fallback-' + tag) / (name + '-tight.rgba')
    fallback = np.frombuffer(fallback_file.read_bytes(), np.uint8).reshape(size)
    record = dict(**case, fallback_vs_independent_cpu=metrics(fallback, reference))
    if name in ('bc1', 'bc1s'):
        stock = np.frombuffer((args.root / 'assets-device' / ('stock-' + tag) /
                              (name + '-tight.rgba')).read_bytes(), np.uint8).reshape(size)
        record['fallback_vs_samsung'] = metrics(fallback, stock)
    else:
        astc = np.frombuffer((args.root / 'assets-device' / ('astc-' + tag) /
                             (name + '-tight.rgba')).read_bytes(), np.uint8).reshape(size)
        record['astc_vs_original'] = metrics(astc, fallback)
        folder = output / tag
        folder.mkdir()
        environment = os.environ.copy()
        environment['BCN_INPUT_BLOCKS'] = str(args.root / 'asset-upload' / case['filename'])
        environment['BCN_ASSET_SIZE'] = f"{case['width']}x{case['height']}"
        encoded = folder / 'encoded.astc'
        subprocess.run([str(args.host_encoder.resolve()), name, 'tight', str(encoded)],
                       env=environment, check=True)
        tga = folder / 'oracle.tga'
        subprocess.run([str(args.astcenc), '-ds' if name.endswith('s') else '-dl',
                        str(encoded), str(tga), '-silent'], check=True)
        pixels, w, h = module.read_tga(tga)
        if (w, h) != (case['width'], case['height']):
            raise ValueError('ASTC oracle size mismatch')
        oracle = np.frombuffer(pixels, np.uint8).reshape(size).copy()
        if name.endswith('s'):
            gamma = oracle[:, :, :3].astype(np.float64) / 255
            oracle[:, :, :3] = np.rint(255 * np.where(gamma <= .04045, gamma / 12.92,
                                                     ((gamma + .055) / 1.055) ** 2.4)).astype(np.uint8)
        record['astc_gpu_vs_arm_oracle'] = metrics(astc, oracle)
        for label, pixels in [('original', fallback), ('astc', astc)]:
            display_rgba(pixels, name.endswith('s')).save(folder / (label + '-rgb.png'))
            Image.fromarray(pixels[:, :, 3]).save(folder / (label + '-alpha.png'))
        error = np.max(np.abs(astc.astype(np.int16) - fallback.astype(np.int16)), axis=2)
        Image.fromarray(np.clip(error * 4, 0, 255).astype(np.uint8)).save(folder / 'error-x4.png')
    records.append(record)
    print(json.dumps(dict(case=tag, format=name,
        fallback_max=record['fallback_vs_independent_cpu']['max_per_channel'],
        astc_max=record.get('astc_vs_original', {}).get('max_per_channel'),
        oracle_max=record.get('astc_gpu_vs_arm_oracle', {}).get('max_per_channel'))), flush=True)

native = [r for r in records if 'fallback_vs_samsung' in r]
astc_records = [r for r in records if 'astc_gpu_vs_arm_oracle' in r]
summary = dict(resources_with_mips=len(records),
    native_bc1_cases=len(native), native_bc1_exact=sum(r['fallback_vs_samsung']['changed_pixels'] == 0 for r in native),
    fallback_independent_cpu_over_2=sum(r['fallback_vs_independent_cpu']['channels_over_2'] > 0 for r in records),
    astc_cases=len(astc_records), astc_arm_oracle_over_2=sum(r['astc_gpu_vs_arm_oracle']['channels_over_2'] > 0 for r in astc_records),
    gpu_tested=True, actual_game_assets=True, game_rendering_cause_proven=False)
(output / 'results.json').write_text(json.dumps(dict(summary=summary, records=records), indent=2) + '\n')
print(json.dumps(summary), flush=True)
chosen = ['stream-pl0070_hair_albm-mip0', 'stream-pl0070_hair_nrmr-mip0',
          'stream-pl0005_body_albm-mip0', 'stream-pl0005_body_nrmr-mip0',
          'stream-sm10_001_indoorplant01a_a_albm-mip0', 'stream-sm10_001_indoorplant01a_a_nrmr-mip0']
sheet = Image.new('RGB', (1000, 300 * len(chosen)), '#20242a')
draw = ImageDraw.Draw(sheet)
for row, tag in enumerate(chosen):
    folder = output / tag
    draw.text((10, row * 300 + 5), tag, fill='white')
    for column, (filename, label) in enumerate([('original-rgb.png', 'BCn original / fallback'),
        ('astc-rgb.png', 'ASTC r7 / GPU'), ('error-x4.png', 'Max RGBA error x4')]):
        image = Image.open(folder / filename)
        image.thumbnail((320, 260))
        draw.text((10 + 330 * column, row * 300 + 20), label, fill='white')
        sheet.paste(image, (10 + 330 * column, row * 300 + 35))
sheet.save(output / 'comparison.png')
if summary['fallback_independent_cpu_over_2'] or summary['astc_arm_oracle_over_2'] or summary['native_bc1_exact'] != len(native):
    raise SystemExit(1)
