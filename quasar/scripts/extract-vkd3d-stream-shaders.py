import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import struct


MASK64 = (1 << 64) - 1
FNV_INITIAL = 0xcbf29ce484222325
FNV_PRIME = 0x100000001b3
SOURCE = 'https://github.com/HansKristian-Work/vkd3d-proton/blob/v2.8/libs/vkd3d/cache.c'


def iterate(value, item):
    return ((value * FNV_PRIME) & MASK64) ^ item


def checksum(payload, key, kind):
    value = FNV_INITIAL
    for byte in payload:
        value = iterate(value, byte)
    for item in (key & 0xffffffff, key >> 32, len(payload), kind):
        value = iterate(value, item)
    return value


def decode_varint(data, byte_count):
    if byte_count < 20 or byte_count % 4 or byte_count > 128 * 1024 * 1024:
        raise ValueError('Invalid decompressed SPIR-V size')
    words = []
    offset = 0
    for _ in range(byte_count // 4):
        value = shift = 0
        while True:
            if offset >= len(data) or shift >= 32:
                raise ValueError('Truncated or overflowing varint')
            byte = data[offset]
            offset += 1
            if shift == 28 and byte & 0x70:
                raise ValueError('Varint exceeds uint32')
            value |= (byte & 0x7f) << shift
            if not byte & 0x80:
                break
            shift += 7
        words.append(value)
    if offset != len(data):
        raise ValueError('Trailing compressed SPIR-V bytes')
    return struct.pack('<' + 'I' * len(words), *words)


def inspect_spirv(data):
    words = struct.unpack('<' + 'I' * (len(data) // 4), data)
    if words[0] != 0x07230203 or words[4] != 0 or not words[3]:
        raise ValueError('Invalid SPIR-V header')
    offset = 5
    opcodes = Counter()
    entry_points = []
    while offset < len(words):
        count, opcode = words[offset] >> 16, words[offset] & 0xffff
        if not count or offset + count > len(words):
            raise ValueError('Invalid SPIR-V instruction bounds')
        opcodes[opcode] += 1
        if opcode == 15:
            if count < 4:
                raise ValueError('Short OpEntryPoint')
            name_bytes = struct.pack('<' + 'I' * (count - 3), *words[offset + 3:offset + count])
            entry_points.append({'execution_model': words[offset + 1],
                                 'id': words[offset + 2],
                                 'name': name_bytes.split(b'\0', 1)[0].decode('utf-8')})
        offset += count
    return {'version': f'{words[1] >> 16 & 0xff}.{words[1] >> 8 & 0xff}',
            'entry_points': entry_points, 'instruction_count': sum(opcodes.values()),
            'op_kill': opcodes[252], 'op_demote_to_helper': opcodes[5380],
            'op_terminate_invocation': opcodes[4416],
            'opcode_counts': dict(sorted(opcodes.items()))}


def extract(data, destination):
    if len(data) < 48 or data[:4] != b'VKS\x04':
        raise ValueError('Only the vkd3d VKS4 stream layout is supported')
    _, vendor, device, reserved, build, interface, uuid = struct.unpack_from('<4sIIIQQ16s', data)
    if reserved:
        raise ValueError('Unsupported reserved stream header field')
    destination.mkdir(parents=True, exist_ok=False)
    shader_dir = destination / 'spirv'
    shader_dir.mkdir()
    records = []
    kinds = Counter()
    shaders = {}
    offset = 48
    tail = None
    while offset < len(data):
        if len(data) - offset < 24:
            tail = {'offset': offset, 'bytes': len(data) - offset, 'reason': 'incomplete_entry_header'}
            break
        key, stored_checksum, size, kind = struct.unpack_from('<QQII', data, offset)
        padded = (size + 7) & ~7
        if padded > len(data) - offset - 24:
            tail = {'offset': offset, 'bytes': len(data) - offset, 'reason': 'incomplete_entry_payload'}
            break
        payload = data[offset + 24:offset + 24 + size]
        if checksum(payload, key, kind) != stored_checksum:
            raise ValueError(f'Entry checksum mismatch at {offset:#x}')
        if kind not in (0, 1, 2):
            raise ValueError(f'Unknown stream entry type {kind}')
        record = {'key': f'{key:016x}', 'offset': offset, 'size': size, 'type': kind,
                  'entry_checksum_valid': True,
                  'payload_sha256': hashlib.sha256(payload).hexdigest()}
        kinds[kind] += 1
        if kind == 0:
            if size < 12:
                raise ValueError('Short SPIR-V entry')
            _, unpacked_size, packed_size = struct.unpack_from('<III', payload)
            if packed_size != size - 12:
                raise ValueError('Compressed SPIR-V length mismatch')
            spirv = decode_varint(payload[12:], unpacked_size)
            record.update(inspect_spirv(spirv))
            digest = hashlib.sha256(spirv).hexdigest()
            if key in shaders and shaders[key] != digest:
                raise ValueError('Duplicate shader cache key with conflicting bytecode')
            shaders[key] = digest
            record.update(spirv_bytes=len(spirv), spirv_sha256=digest,
                          file=f'spirv/{key:016x}.spv')
            (destination / record['file']).write_bytes(spirv)
        records.append(record)
        offset += 24 + padded
    result = {'source': SOURCE, 'scope': 'Read-only shader extraction from a copied cache; no shader execution',
              'cache_sha256': hashlib.sha256(data).hexdigest(), 'cache_bytes': len(data),
              'header': {'vendor_id': vendor, 'device_id': device, 'build': f'{build:016x}',
                         'shader_interface': f'{interface:016x}', 'cache_uuid': uuid.hex()},
              'entries': len(records), 'unique_shaders': len(shaders), 'type_counts': dict(kinds),
              'complete': tail is None, 'incomplete_tail': tail, 'records': records}
    (destination / 'manifest.json').write_text(json.dumps(result, indent=2) + '\n')
    return result


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('cache', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    result = extract(args.cache.read_bytes(), args.output)
    print(json.dumps({key: result[key] for key in
                      ('cache_sha256', 'cache_bytes', 'entries', 'unique_shaders', 'complete', 'incomplete_tail')}))


if __name__ == '__main__':
    main()
