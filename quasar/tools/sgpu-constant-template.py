"""Bounded capture-derived program construction, NOT a general ISA compiler.

Only constants 1, 2, 64, 65, 66 and 0x12345678 have recorded compiler evidence.
Uses the add2 capture as a fixed template; checks full source/output SHA256.
No device access. Outputs are exclusive and original evidence is never edited.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct

SOURCE_SHA256 = '0ff0149882d899c8db6193e5ca3da4f2816c979170d1aa6641e1606c58a147e7'
OBSERVED = {
    1: ('0x80008102', 'd3c524cfee0e5132305a92161005b1b5a36896157646bcc3cc36193fabbdd052'),
    2: ('0x80008202', SOURCE_SHA256),
    64: ('0x8000c002', '3e80c8c9280ea0b78478789cfc84a916f3adac0ef33da9764d4f5a473a1506b7'),
    65: ('0x8000ff02', '309ecc2bac68833990de60d6b25ef9308bedb00f711e0e4ea04db6ce89b7b0df'),
    66: ('0x8000ff02', '832d8fd3b91f5ad04eaf8e33c325019ee099d3373a08f17083eb6819b46df4f3'),
    0x12345678: ('0x8000ff02', '56bba12d9356fe9ce074a180c4ac40e922fd1c563fdbb4515ef92cada30dbd42'),
}

def construct(source, constant):
    if len(source) != 65536 or hashlib.sha256(source).hexdigest() != SOURCE_SHA256:
        raise ValueError('Source must be the exact verified add2 capture')
    if constant not in OBSERVED:
        raise ValueError('Constant outside observed set: 1, 2, 64, 65, 66, 0x12345678')
    word, digest = OBSERVED[constant]
    result = bytearray(source)
    struct.pack_into('<I', result, 0x0c, int(word, 16))
    if constant >= 65:
        # Observed +65 inserts one DWORD after +0x0c and shifts the suffix.
        # Consume four of the zero bytes before metadata, which stays at +0x140.
        if source[0x134:0x140] != bytes(12):
            raise ValueError('Unexpected space before metadata')
        result[0x14:0x138] = source[0x10:0x134]
        struct.pack_into('<I', result, 0x10, constant)
    if hashlib.sha256(result).hexdigest() != digest:
        raise ValueError('Constructed bytes differ from hardware-verified capture')
    return bytes(result)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('output_directory', type=Path)
    args = parser.parse_args()
    source = args.source.read_bytes()
    # Validate every result before creating any output.
    results = {c: construct(source, c) for c in OBSERVED}
    args.output_directory.mkdir(exist_ok=False)
    records = []
    for constant, program in results.items():
        path = args.output_directory / f'add{constant}.bin'
        with path.open('xb') as stream:
            stream.write(program)
        records.append({'constant': constant, 'file': path.name,
                        'sha256': hashlib.sha256(program).hexdigest(),
                        'bytes': len(program), 'matches_verified_capture': True})
    manifest = {'kind': 'capture-derived bounded template, not independent compiler',
                'source': str(args.source.resolve()), 'source_sha256': SOURCE_SHA256,
                'generator_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                'outputs': records, 'device_submit_this_tool': False}
    with (args.output_directory / 'manifest.json').open('x', encoding='utf-8') as stream:
        json.dump(manifest, stream, indent=2)
        stream.write('\n')
    print(json.dumps(manifest, indent=2))

if __name__ == '__main__':
    main()
