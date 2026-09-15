"""Offline packet framing of our captured IBs; names are hypotheses until correlated.
Never executes or replays commands. Offsets are DWORD register addresses.
"""
import argparse
import re
import struct
from pathlib import Path

p=argparse.ArgumentParser()
p.add_argument('log',type=Path)
p.add_argument('captures',type=Path)
a=p.parse_args()
seq=0
for line in a.log.read_text(encoding='utf-8-sig').splitlines():
    m=re.match(r'capture_cs=(\d+)',line)
    if m: seq=int(m[1])
    m=re.match(r'IB va=([0-9a-f]+) bytes=(\d+)',line)
    if not m: continue
    address,size=int(m[1],16),int(m[2])
    data=None
    for path in a.captures.glob(f'cs-{seq:03d}-*.bin'):
        base=int(re.search(r'-va([0-9a-f]+)\.bin',path.name)[1],16)
        if base<=address and address+size<=base+path.stat().st_size:
            data=path.read_bytes()[address-base:address-base+size];break
    print(f'CS {seq} IB {address:x} size {size} file={path.name if data else "MISSING"}')
    if data is None: continue
    words=struct.unpack(f'<{size//4}I',data)
    i=0
    while i<len(words):
        h=words[i]
        if h==0xffff1000: i+=1;continue
        kind=h>>30
        if kind==2: i+=1;continue
        if kind!=3: print(f'  +{i*4:04x} unknown={h:08x} STOP');break
        n=((h>>16)&0x3fff)+2
        if i+n>len(words): print(f'  +{i*4:04x} truncated={h:08x} STOP');break
        op=(h>>8)&255;payload=words[i+1:i+n]
        print(f'  +{i*4:04x} header={h:08x} op={op:02x} '+' '.join(f'{w:08x}' for w in payload))
        if op==0x76 and payload:
            for j,w in enumerate(payload[1:]): print(f'    SH[{0x2c00+(payload[0]&0xffff)+j:04x}]={w:08x}')
        i+=n
