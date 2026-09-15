"""Saved-device-evidence audit. Does not claim to execute a GPU on the host."""
import hashlib
import json
import re
import struct
import unittest
from pathlib import Path

ROOT=Path(__file__).resolve().parents[2]
REPORT=ROOT/'data/devices/SM-S926B/2026-09-07-shader-01'

def log(name):
    return (REPORT/(name+'.log')).read_text(encoding='utf-8-sig')

def opcodes(text):
    words=[int(v,16) for v in re.findall(r'^ib\[\d+\]=0x([0-9a-f]+)$',text,re.M)]
    assert len(words)==256
    i=0
    while i<len(words):
        h=words[i]
        if h==0xffff1000:
            i+=1
            continue
        assert h>>30==3
        n=((h>>16)&0x3fff)+2
        assert i+n<=len(words)
        yield (h>>8)&255
        i+=n

class ShaderEvidence(unittest.TestCase):
    def test_log_hashes(self):
        for p in REPORT.glob('*.json'):
            if p.name!='artifacts.json':
                m=json.loads(p.read_text(encoding='utf-8-sig'))
                self.assertEqual(hashlib.sha256(p.with_suffix('.log').read_bytes()).hexdigest(),m['logSha256'].lower())

    def test_vendor_reference(self):
        for name in ['vendor-reference-baseline','vendor-capture-01','vendor-capture-02','vendor-capture-03-compute']:
            self.assertIn('mismatches=0 vendor_shader=PASS independent_driver=0',log(name))
        self.assertIn('ip=1 instance=0 ring=1',log('vendor-capture-03-compute'))

    def test_shader_origin(self):
        directory=REPORT/'capture-03'
        shader=directory/'cs-001-map-009-h10-va100040000.bin'
        descriptor=directory/'cs-001-map-010-h11-va100050000.bin'
        self.assertEqual(hashlib.sha256(shader.read_bytes()).hexdigest(),'8d8b8af7c575a21887d9b3d84131c1375560c9ea566165515ee4c42269c409f4')
        self.assertEqual(hashlib.sha256(descriptor.read_bytes()).hexdigest(),'97b62ae3249c6dcacdcef1facad6fdd78353ccdfd9f6559489930b7a7901e11d')
        self.assertEqual(struct.unpack('<4I',descriptor.read_bytes()[:16]),(0x80000,3,65536,0x30014fac))
        self.assertIn('SH[2e0c]=01000400',(REPORT/'decoded-compute.txt').read_text(encoding='utf-8-sig'))

    def test_independent_successes(self):
        for name,value in [('independent-submit-01','13579bdf'),('independent-submit-02','2468ace0'),
                           ('independent-submit-03','deadbeef'),('independent-submit-04-final','13579bdf')]:
            text=log(name)
            self.assertIn(f'readback=0x{value} expected=0x{value} changed_words=1 bad_guards=0',text)
            self.assertIn('result=PASS status=0 fence_completed=1 memory_effect_verified=1',text)
            self.assertIn('op=WAIT_CS request=0xc0206449 raw=0 errno=0',text)
            self.assertEqual(text.count('fault_count=0'),2)
            self.assertEqual(text.count('hangs=0 reset=0'),2)
            ops=list(opcodes(text))
            self.assertEqual(ops.count(0x15),1)
            self.assertNotIn(0x37,ops)  # No WRITE_DATA packet can imitate shader output.
            self.assertTrue(set(ops)<={0x76,0x15,0x58})

    def test_no_dispatch_control(self):
        text=log('independent-no-dispatch')
        self.assertIn('no_dispatch_control=PASS',text)
        self.assertIn('changed_words=0 bad_guards=0',text)
        self.assertIn('result=PASS status=0 fence_completed=1 memory_effect_verified=0',text)
        self.assertNotIn(0x15,list(opcodes(text)))
        self.assertNotIn(0x37,list(opcodes(text)))

    def test_build_hashes(self):
        for suffix in ('01','02'):
            d=ROOT/f'archive/radv-xclipse940/build-shader-20260907-{suffix}'
            m=json.loads((d/'build-manifest.json').read_text(encoding='utf-8-sig'))
            self.assertEqual(hashlib.sha256((d/'sgpu-shader-probe').read_bytes()).hexdigest(),m['artifact']['Hash'].lower())
            self.assertEqual(hashlib.sha256((d/'sgpu-shader-ib.h').read_bytes()).hexdigest(),m['inputs'][0]['Hash'].lower())

if __name__=='__main__':
    unittest.main()
