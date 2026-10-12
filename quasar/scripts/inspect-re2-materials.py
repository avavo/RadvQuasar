import argparse
import json
import struct
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument('--samples', type=Path, required=True)
args = parser.parse_args()
records = []
for folder in sorted(args.samples.iterdir()):
    file = folder / 'original.mdf2'
    if not file.exists():
        continue
    data = file.read_bytes()
    if data[:4] != b'MDF\x00':
        raise ValueError(f'Unexpected material header: {file}')
    count = struct.unpack_from('<H', data, 6)[0]
    if count > 1024 or 16 + 80 * count > len(data):
        raise ValueError('Invalid MDF21 material table')

    def string(offset):
        if offset >= len(data) or offset % 2:
            raise ValueError('Invalid UTF16 offset')
        end = offset
        while end + 2 <= len(data) and data[end:end + 2] != b'\x00\x00':
            end += 2
        if end + 2 > len(data):
            raise ValueError('Unterminated material string')
        return data[offset:end].decode('utf-16le')

    for i in range(count):
        start = 16 + 80 * i
        name_offset = struct.unpack_from('<Q', data, start)[0]
        parameter_count, texture_count = struct.unpack_from('<II', data, start + 16)
        shader_type, flags = struct.unpack_from('<II', data, start + 32)
        parameters_offset, textures_offset, first_name, values_offset, master_offset = struct.unpack_from('<5Q', data, start + 40)
        textures = []
        for j in range(texture_count):
            type_offset, hashes, path_offset, padding = struct.unpack_from('<4Q', data, textures_offset + 32 * j)
            textures.append(dict(type=string(type_offset), path=string(path_offset)))
        parameters = {}
        for j in range(parameter_count):
            description, hashes, offset, size = struct.unpack_from('<QQII', data, parameters_offset + 24 * j)
            if size > 16 or values_offset + offset + 4 * size > len(data):
                raise ValueError('Invalid material parameter')
            parameters[string(description)] = list(struct.unpack_from('<' + 'f' * size, data, values_offset + offset))
        record = dict(file=folder.name, index=i, name=string(name_offset), master_material=string(master_offset),
                      shader_type=shader_type, flags=flags, textures=textures, parameters=parameters)
        records.append(record)
    print(json.dumps(dict(file=folder.name, materials=count, names=[r['name'] for r in records if r['file'] == folder.name])))
(args.samples / 'material-bindings.json').write_text(json.dumps(dict(
    layout_source='https://github.com/SilverEzredes/fmt_RE_MESH-Noesis-Plugin_SILVER',
    format='MDF2.21 / 80-byte material headers', records=records), indent=2) + '\n')
