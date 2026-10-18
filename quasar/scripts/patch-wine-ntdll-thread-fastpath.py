"""Produce an experimental self-context fast path for one verified Winlator Wine build.

Writes a separate candidate; never installs it. Original dynamic symbols, server
protocol, Android note, relocations and all existing section contents are retained.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct

SOURCE_SHA256 = '0ce40b5d5077d588a50b371291d0821815e34117da8080e3955f595185d2a6e6'
SITE = 0x5c6d4
SELF = 0x5c708
CODE_VA = 0xd0400
LOAD_VA = 0xd0000
PAGE = 0x1000
PH = struct.Struct('<IIQQQQQQ')
SH = struct.Struct('<IIQQQQIIQQ')


def align(n, a):
    return (n + a - 1) & -a


def branch(pc, target, conditional=False):
    delta = target - pc
    bits = 19 if conditional else 26
    if delta % 4 or not -(1 << (bits + 1)) <= delta < (1 << (bits + 1)):
        raise ValueError('Branch out of range')
    immediate = (delta // 4) & ((1 << bits) - 1)
    return (0x54000000 | immediate << 5) if conditional else (0x14000000 | immediate)


def patch(original):
    if hashlib.sha256(original).hexdigest() != SOURCE_SHA256:
        raise ValueError('Input does not match the reviewed Wine binary')
    if original[:7] != b'\x7fELF\x02\x01\x01' or struct.unpack_from('<HH', original, 16) != (3, 183):
        raise ValueError('Expected little-endian AArch64 shared object')
    phoff, shoff = struct.unpack_from('<QQ', original, 32)
    phentsize, phnum, shentsize, shnum, shstrndx = struct.unpack_from('<HHHHH', original, 54)
    if (phentsize, shentsize) != (PH.size, SH.size):
        raise ValueError('Unexpected ELF header sizes')
    phdrs = [list(PH.unpack_from(original, phoff + i * PH.size)) for i in range(phnum)]
    shdrs = [list(SH.unpack_from(original, shoff + i * SH.size)) for i in range(shnum)]
    loads = [p for p in phdrs if p[0] == 1]
    if align(max(p[3] + p[6] for p in loads), PAGE) > LOAD_VA:
        raise ValueError('New segment would overlap an existing mapping')

    def file_offset(va):
        matches = [p[2] + va - p[3] for p in loads if p[3] <= va < p[3] + p[5]]
        if len(matches) != 1:
            raise ValueError('Ambiguous/unmapped instruction address')
        return matches[0]

    site_offset = file_offset(SITE)
    if struct.unpack_from('<I', original, site_offset)[0] != 0x910003e2:
        raise ValueError('Displaced instruction is not mov x2, sp')
    # cmn x20,#2; b.eq self; mov x2,sp; b original_nonself_path
    words = [0xb1000a9f, branch(CODE_VA + 4, SELF, True),
             0x910003e2, branch(CODE_VA + 12, SITE + 4)]
    code = struct.pack('<4I', *words)
    new_offset = align(len(original), PAGE)
    data = bytearray(original)
    data.extend(bytes(new_offset + 0x400 + len(code) - len(data)))
    data[new_offset + 0x400:] = code
    struct.pack_into('<I', data, site_offset, branch(SITE, CODE_VA))

    # Relocate the complete program-header table instead of destroying PT_NOTE.
    table_size = (phnum + 1) * PH.size
    if table_size > 0x400:
        raise ValueError('Program headers overlap code')
    for p in phdrs:
        if p[0] == 6:  # PT_PHDR
            p[:] = [6, 4, new_offset, LOAD_VA, LOAD_VA, table_size, table_size, 8]
    insert = max(i for i, p in enumerate(phdrs) if p[0] == 1) + 1
    phdrs.insert(insert, [1, 5, new_offset, LOAD_VA, LOAD_VA, 0x400 + len(code),
                          0x400 + len(code), PAGE])
    for i, p in enumerate(phdrs):
        PH.pack_into(data, new_offset + i * PH.size, *p)
    struct.pack_into('<Q', data, 32, new_offset)
    struct.pack_into('<H', data, 56, len(phdrs))

    strings_header = shdrs[shstrndx]
    strings = original[strings_header[4]:strings_header[4] + strings_header[5]]
    name = len(strings)
    strings += b'.text.quasar_ntself\0'
    strings_header[4], strings_header[5] = len(data), len(strings)
    data.extend(strings)
    shdrs.append([name, 1, 6, CODE_VA, new_offset + 0x400, len(code), 0, 0, 4, 0])
    new_shoff = align(len(data), 8)
    data.extend(bytes(new_shoff + len(shdrs) * SH.size - len(data)))
    for i, s in enumerate(shdrs):
        SH.pack_into(data, new_shoff + i * SH.size, *s)
    struct.pack_into('<Q', data, 40, new_shoff)
    struct.pack_into('<H', data, 60, len(shdrs))
    return bytes(data)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('source', type=Path)
    p.add_argument('output', type=Path)
    a = p.parse_args()
    original = a.source.read_bytes()
    candidate = patch(original)
    a.output.parent.mkdir(parents=True, exist_ok=True)
    with a.output.open('xb') as f:
        f.write(candidate)
    manifest = {'source_sha256': SOURCE_SHA256,
                'candidate_sha256': hashlib.sha256(candidate).hexdigest(),
                'kind': 'experimental-self-context-only',
                'patch_site': hex(SITE), 'code_va': hex(CODE_VA),
                'suspend_poll_changed': False, 'device_tested': False,
                'server_protocol_changed': False}
    a.output.with_suffix('.manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(json.dumps(manifest, indent=2))


if __name__ == '__main__':
    main()
