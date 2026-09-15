"""Audit the isolated +1/+2 native operand change and real memory effects."""
import hashlib
import json
import unittest
from pathlib import Path
from test_program_evidence import words
from test_shader_evidence import opcodes

ROOT=Path(__file__).resolve().parents[2]
REPORT=ROOT/'data/devices/SM-S926B/2026-09-07-add2-01'
def log(name): return (REPORT/(name+'.log')).read_text(encoding='utf-8-sig')

class AddTwoEvidence(unittest.TestCase):
    def test_single_byte_delta(self):
        name='cs-001-map-009-h10-va100040000.bin'
        a=(ROOT/'data/devices/SM-S926B/2026-09-07-add1-01/capture-add1'/name).read_bytes()
        b=(REPORT/'capture-add2'/name).read_bytes()
        self.assertEqual(len(a),65536)
        self.assertEqual(len(b),65536)
        self.assertEqual([(i,x,y) for i,(x,y) in enumerate(zip(a,b)) if x!=y],[(0x0d,0x81,0x82)])
        self.assertEqual(hashlib.sha256(b).hexdigest(),'0ff0149882d899c8db6193e5ca3da4f2816c979170d1aa6641e1606c58a147e7')

    def test_arithmetic_and_input(self):
        for name,value,expected in [('add2',0x13579bdf,0x13579be1),('repeat',0x2468ace0,0x2468ace2),('wrap',0xfffffffe,0)]:
            text=log(name)
            self.assertIn(f'input=0x{value:08x} expected=0x{expected:08x}',text)
            self.assertIn('add_two=1',text)
            self.assertIn(f'readback=0x{expected:08x} expected=0x{expected:08x} changed_words=1 bad_guards=0',text)
            self.assertIn('result=PASS status=0 fence_completed=1 memory_effect_verified=1',text)
            for state in ['fault_count=0','hangs=0 reset=0 flags=0x0','state2_flags=0x0']:
                self.assertEqual(text.count(state),2)
            ib=words(text)
            self.assertEqual([ib[i+1] for i,x in enumerate(ib[:-1]) if x==0x242],[value])
            self.assertNotIn(0x37,list(opcodes(text)))
        self.assertEqual(len(words(log('add2'))),256)
        self.assertEqual(words(log('add2')),words(log('baseline-add1')))
        self.assertIn('readback=0x13579be0 expected=0x13579be0',log('baseline-add1'))
        self.assertIn('readback=13579be1 expected=13579be1 mismatches=0 vendor_shader=PASS',log('vendor-add2'))

    def test_provenance(self):
        for path in REPORT.glob('*.json'):
            record=json.loads(path.read_text(encoding='utf-8-sig'))
            if 'logSha256' in record:
                self.assertEqual(hashlib.sha256(path.with_suffix('.log').read_bytes()).hexdigest(),record['logSha256'].lower())
        build=ROOT/'archive/radv-xclipse940/build-shader-add2-20260907-01'
        record=json.loads((build/'build-manifest.json').read_text(encoding='utf-8-sig'))
        digest=hashlib.sha256((build/'sgpu-shader-probe').read_bytes()).hexdigest()
        self.assertEqual(digest,record['artifact']['Hash'].lower())
        self.assertIn(digest,log('identity'))
        vendor=ROOT/'archive/radv-xclipse940/build-reference-add2-20260907-01'
        record=json.loads((vendor/'manifest.json').read_text(encoding='utf-8-sig'))
        self.assertTrue(record['addTwo'])
        self.assertFalse(record['addOne'])
        self.assertEqual(record['outputIndex'],16)
        for entry in record['files']:
            path=vendor/entry['Path'].replace('\\','/').split('/')[-1]
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(),entry['Hash'].lower())

    def test_controls(self):
        self.assertIn('prepared=PASS CS_not_called',log('prepare'))
        text=log('no-dispatch')
        self.assertIn('no_dispatch_control=PASS',text)
        self.assertIn('changed_words=0 bad_guards=0',text)
        self.assertIn('fence_completed=1 memory_effect_verified=0',text)
        self.assertNotIn(0x15,list(opcodes(text)))

if __name__=='__main__': unittest.main()
