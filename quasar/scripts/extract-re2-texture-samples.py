import argparse
import hashlib
import json
import re
import shlex
import struct
import subprocess
import zlib
from pathlib import Path

import mmh3
import zstandard


def digest(data):
    return hashlib.sha256(data).hexdigest()


def remote_range(adb, serial, path, offset, size):
    block = 4096
    start = offset // block
    padding = offset % block
    count = (padding + size + block - 1) // block
    command = f'dd if={shlex.quote(path)} bs={block} skip={start} count={count}'
    result = subprocess.run([str(adb), '-s', serial, 'exec-out', command],
                            capture_output=True, check=True, timeout=60)
    payload = result.stdout[padding:padding + size]
    if len(payload) != size:
        raise ValueError(f'Short remote read: {path} {offset} {size}')
    return payload


def parse_tex(data):
    if len(data) < 40 or data[:4] != b'TEX\x00':
        raise ValueError('Not a TEX resource')
    version, width, height, depth = struct.unpack_from('<IHHH', data, 4)
    if version != 34 or depth != 1:
        raise ValueError(f'Unsupported TEX layout: version={version}, depth={depth}')
    images = data[14] or 256
    if data[15] % 16 or not data[15]:
        raise ValueError('Invalid mip table size')
    mip_count = data[15] // 16
    dxgi, tile, streaming, unknown = struct.unpack_from('<4I', data, 16)
    formats = {71: ('bc1', 8), 72: ('bc1s', 8), 74: ('bc2', 16), 75: ('bc2s', 16),
               77: ('bc3', 16), 78: ('bc3s', 16), 80: ('bc4', 8), 81: ('bc4s', 8),
               83: ('bc5', 16), 84: ('bc5s', 16), 95: ('bc6', 16), 96: ('bc6s', 16),
               98: ('bc7', 16), 99: ('bc7s', 16)}
    name, block_bytes = formats.get(dxgi, (f'dxgi-{dxgi}', 0))
    mips = []
    for image in range(images):
        for level in range(mip_count):
            offset, pitch, size = struct.unpack_from('<QII', data, 40 + 16 * (image * mip_count + level))
            w, h = max(1, width >> level), max(1, height >> level)
            if offset + size > len(data):
                raise ValueError('Mip beyond resource')
            tight_pitch = ((w + 3) // 4) * block_bytes
            rows = (h + 3) // 4
            if block_bytes and (pitch < tight_pitch or size < pitch * rows):
                raise ValueError('Mip pitch or size inconsistent with header')
            mips.append(dict(image=image, level=level, width=w, height=h, offset=offset,
                             pitch=pitch, size=size, tight_pitch=tight_pitch))
    return dict(version=version, width=width, height=height, depth=depth, images=images,
                mip_count=mip_count, dxgi=dxgi, format=name, tile=tile,
                streaming=streaming, unknown=unknown, mips=mips)


parser = argparse.ArgumentParser()
parser.add_argument('--adb', type=Path, required=True)
parser.add_argument('--serial', required=True)
parser.add_argument('--game-dir', required=True)
parser.add_argument('--list', type=Path, required=True)
parser.add_argument('--selection', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--extra-archive', action='append', default=[])
args = parser.parse_args()
args.output.mkdir(parents=True, exist_ok=False)
selection = json.loads(args.selection.read_text())
patterns = [re.compile(pattern) for pattern in selection['patterns']]
names = [line.strip() for line in args.list.read_text(encoding='utf-8-sig').splitlines()]
selected = [name for name in names if any(pattern.search(name) for pattern in patterns)]
if not selected or len(selected) > selection.get('max_resources', 64):
    raise ValueError(f'Unexpected selected resource count: {len(selected)}')

entries = {}
archives = []
for pak in ['re_chunk_000.pak', 're_chunk_000.pak.patch_001.pak', 're_chunk_000.pak.patch_002.pak'] + args.extra_archive:
    path = args.game_dir.rstrip('/') + '/' + pak
    header = remote_range(args.adb, args.serial, path, 0, 16)
    magic, major, minor, flags, count, fingerprint = struct.unpack('<4sBBHII', header)
    if magic != b'KPKA' or (major, minor, flags) != (4, 0, 0) or count > 1000000:
        raise ValueError(f'Unsupported PAK header: {pak} {(magic, major, minor, flags, count)}')
    table = remote_range(args.adb, args.serial, path, 16, count * 48)
    (args.output / (pak.replace('/', '-') + '.index')).write_bytes(header + table)
    archives.append(dict(path=path, version=f'{major}.{minor}', flags=flags, entries=count,
                         fingerprint=fingerprint, index_sha256=digest(header + table)))
    for i in range(count):
        low, high, offset, compressed, size, attributes, checksum = struct.unpack_from('<IIQQQQQ', table, 48 * i)
        entries[(high << 32) | low] = dict(pak=pak, offset=offset, compressed_size=compressed,
            size=size, attributes=attributes, checksum=checksum, index=i)

records = []
total = 0
for name in selected:
    low = mmh3.hash(name.lower().encode('utf-16le'), 0xffffffff, signed=False)
    high = mmh3.hash(name.upper().encode('utf-16le'), 0xffffffff, signed=False)
    key = high << 32 | low
    entry = entries.get(key)
    if entry is None:
        print(f'missing={name}', flush=True)
        continue
    if entry['attributes'] & 0xff0000:
        raise ValueError('Encrypted resource not supported')
    total += entry['compressed_size']
    if entry['size'] > 33554432 or total > selection.get('max_compressed_bytes', 268435456):
        raise ValueError('Sample extraction size limit exceeded')
    stored = remote_range(args.adb, args.serial, args.game_dir.rstrip('/') + '/' + entry['pak'],
                          entry['offset'], entry['compressed_size'])
    compression = entry['attributes'] & 15
    if compression == 0:
        data = stored
    elif compression == 1:
        data = zlib.decompress(stored, -15)
    elif compression == 2:
        data = zstandard.ZstdDecompressor().decompress(stored, max_output_size=entry['size'])
    else:
        raise ValueError(f'Unsupported compression: {compression}')
    if len(data) != entry['size']:
        raise ValueError('Decompressed size mismatch')
    tag = ('stream-' if '/streaming/' in name else '') + Path(name).name
    folder = args.output / tag
    folder.mkdir()
    (folder / ('original.tex' if data[:4] == b'TEX\x00' else 'original.mdf2')).write_bytes(data)
    tex = parse_tex(data) if data[:4] == b'TEX\x00' else None
    record = dict(path=name, path_hash=f'{key:016x}', folder=tag, **entry,
                  stored_sha256=digest(stored), tex_sha256=digest(data), tex=tex)
    for mip in tex['mips'] if tex else []:
        if not mip['tight_pitch']:
            continue
        raw = data[mip['offset']:mip['offset'] + mip['size']]
        rows = (mip['height'] + 3) // 4
        tight = b''.join(raw[row * mip['pitch']:row * mip['pitch'] + mip['tight_pitch']] for row in range(rows))
        filename = f"image{mip['image']}-mip{mip['level']}.blocks"
        (folder / filename).write_bytes(tight)
        mip['blocks_file'] = filename
        mip['blocks_sha256'] = digest(tight)
    (folder / 'metadata.json').write_text(json.dumps(record, indent=2) + '\n')
    records.append(record)
    print(f"sample={tag} format={tex['format']} size={tex['width']}x{tex['height']} mips={tex['mip_count']}" if tex else f"sample={tag} bytes={len(data)}", flush=True)
manifest = dict(game_directory=args.game_dir, source='Read-only selective PAK extraction over ADB',
                parser_sources=['https://github.com/Ekey/REE.PAK.Tool',
                                'https://github.com/SilverEzredes/fmt_RE_MESH-Noesis-Plugin_SILVER'],
                list_sha256=digest(args.list.read_bytes()), selection=selection, archives=archives,
                compressed_bytes_read=total, requested=len(selected), extracted=len(records), records=records)
(args.output / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
if len(records) != len(selected):
    raise SystemExit('Some selected resources were not found')
