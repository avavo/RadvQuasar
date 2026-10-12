import argparse
import importlib.util
import json
import os
from pathlib import Path
import subprocess

import numpy as np
from PIL import Image, ImageDraw

parser = argparse.ArgumentParser()
parser.add_argument('--root', type=Path, required=True)
parser.add_argument('--encoder', type=Path, required=True)
parser.add_argument('--astcenc', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--repro', action='store_true')
parser.add_argument('--device-dir', type=Path)
parser.add_argument('--oracle-dir', type=Path)
args = parser.parse_args()
args.output.mkdir(parents=True, exist_ok=False)
spec = importlib.util.spec_from_file_location('pack', Path(__file__).with_name('test-astc-pack.py'))
pack = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pack)


def metric(reference, image):
    delta = np.abs(image.astype(np.int16) - reference.astype(np.int16))
    alpha = reference[..., 3]
    return dict(max=int(delta.max()), mean_rgba=delta.mean(axis=(0, 1)).tolist(),
                squared_rgba=((delta.astype(np.int64) ** 2).sum(axis=(0, 1))).tolist(),
                pixels_over_16=int(np.any(delta > 16, axis=2).sum()),
                alpha_cutoff_flips=int(((alpha >= 128) != (image[..., 3] >= 128)).sum()),
                opaque_changed=int(((alpha == 255) & (image[..., 3] != 255)).sum()),
                transparent_changed=int(((alpha == 0) & (image[..., 3] != 0)).sum()))


cases = json.loads((args.root / 'asset-cases.json').read_text())
records = []
for case in cases:
    if not case['format'].startswith('bc7'):
        continue
    tag, fmt = case['tag'], case['format']
    if args.repro:
        source = args.root / 'asset-comparison/repro-blocks' / tag
        if not source.exists():
            continue
        raw = source / 'original.bc7'
        w = h = 4
        original = np.frombuffer((source / 'original.rgba').read_bytes(), np.uint8).reshape(h, w, 4)
        previous = np.frombuffer((source / 'astc.rgba').read_bytes(), np.uint8).reshape(h, w, 4)
    else:
        raw = args.root / 'asset-upload' / case['filename']
        w, h = case['width'], case['height']
        original = np.frombuffer((args.root / 'assets-device' / ('fallback-' + tag) /
            (fmt + '-tight.rgba')).read_bytes(), np.uint8).reshape(h, w, 4)
        previous = np.frombuffer((args.root / 'assets-device' / ('astc-' + tag) /
            (fmt + '-tight.rgba')).read_bytes(), np.uint8).reshape(h, w, 4)
    if args.oracle_dir:
        current = np.frombuffer((args.oracle_dir / (tag + '.rgba')).read_bytes(), np.uint8).reshape(h, w, 4)
    else:
        env = dict(os.environ, BCN_INPUT_BLOCKS=str(raw.resolve()), BCN_ASSET_SIZE=f'{w}x{h}')
        encoded, tga = args.output / (tag + '.astc'), args.output / (tag + '.tga')
        subprocess.run([str(args.encoder.resolve()), fmt, 'tight', str(encoded.resolve())], env=env, check=True)
        subprocess.run([str(args.astcenc), '-ds' if fmt.endswith('s') else '-dl', str(encoded), str(tga), '-silent'], check=True)
        pixels, actual_w, actual_h = pack.read_tga(tga)
        assert (actual_w, actual_h) == (w, h)
        current = np.frombuffer(pixels, np.uint8).reshape(h, w, 4).copy()
        if fmt.endswith('s'):
            gamma = current[..., :3].astype(np.float64) / 255
            current[..., :3] = np.rint(255 * np.where(gamma <= .04045, gamma / 12.92,
                ((gamma + .055) / 1.055) ** 2.4)).astype(np.uint8)
    oracle_metric = None
    if args.device_dir:
        gpu = np.frombuffer((args.device_dir / ('astc-' + tag) / (fmt + '-tight.rgba')).read_bytes(), np.uint8).reshape(h, w, 4)
        oracle_metric = metric(current, gpu)
        current = gpu
    (args.output / (tag + '.rgba')).write_bytes(current.tobytes())
    record = dict(case=tag, pixels=w*h, r7=metric(original, previous), r8=metric(original, current))
    if oracle_metric:
        record['gpu_vs_arm_oracle'] = oracle_metric
    records.append(record)
    print(json.dumps(record), flush=True)
status = all(r['r8'][k] <= r['r7'][k] for r in records
             for k in ['alpha_cutoff_flips', 'opaque_changed', 'transparent_changed'])
if args.device_dir:
    status = status and all(r['gpu_vs_arm_oracle']['max'] <= 2 for r in records)
(args.output / 'results.json').write_text(json.dumps(dict(alpha_coverage_nonregression=status,
    oracle='Arm astcenc', gpu_tested=bool(args.device_dir), records=records), indent=2) + '\n')
if not status:
    raise SystemExit(1)
