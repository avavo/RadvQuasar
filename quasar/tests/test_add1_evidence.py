"""Arithmetic input/output separation and saved native program provenance."""
import hashlib
import json
import struct
import unittest
from pathlib import Path
from test_program_evidence import words
from test_shader_evidence import opcodes

ROOT=Path(__file__).resolve().parents[2]
REPORT=ROOT/'data/devices/SM-S926B/2026-09-07-add1-01'
def log(name): return (REPORT/(name+'.log')).read_text(encoding='utf-8-sig')

class AddOneEvidence(unittest.TestCase):
    def test_arithmetic_inputs_outputs_and_fences(self):
        for name, value, expected in [('add1',0x13579bdf,0x13579be0),('repeat',0x2468ace0,0x2468ace1),('wrap',0xffffffff,0)]:
            text=log(name)
            self.assertIn(f'input=0x{value:08x} expected=0x{expected:08x} add_one=1',text)
            self.assertIn(f'readback=0x{expected:08x} expected=0x{expected:08x} changed_words=1 bad_guards=0',text)
            self.assertIn('result=PASS status=0 fence_completed=1 memory_effect_verified=1',text)
            self.assertEqual(text.count('fault_count=0'),2)
            self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'),2)
            self.assertEqual(text.count('state2_flags=0x0'),2)
            ib=words(text)
            self.assertEqual([ib[i+1] for i,x in enumerate(ib[:-1]) if x==0x242],[value])
            self.assertNotIn(0x37,list(opcodes(text)))

    def test_same_ib_different_result(self):
        self.assertEqual(len(words(log('baseline'))),256)
        self.assertEqual(words(log('baseline')),words(log('add1')))
        self.assertIn('readback=0x13579bdf expected=0x13579bdf',log('baseline'))
        self.assertIn('vendor_shader=PASS independent_driver=0',log('vendor-add1'))
        self.assertIn('readback=13579be0 expected=13579be0 mismatches=0',log('vendor-add1'))

    def test_native_changes(self):
        name='cs-001-map-009-h10-va100040000.bin'
        original=(ROOT/'data/devices/SM-S926B/2026-09-07-shader-01/capture-03'/name).read_bytes()
        variant=(REPORT/'capture-add1'/name).read_bytes()
        self.assertEqual(len(variant),65536)
        self.assertEqual(hashlib.sha256(variant).hexdigest(),'d3c524cfee0e5132305a92161005b1b5a36896157646bcc3cc36193fabbdd052')
        offsets=[i for i in range(0,len(original),4) if original[i:i+4]!=variant[i:i+4]]
        self.assertEqual(offsets,list(range(0x0c,0x34,4))+[0x12c,0x130])
        self.assertEqual(original[0x140:],variant[0x140:])
        self.assertEqual(struct.unpack_from('<I',variant,0x0c)[0],0x80008102)

    def test_provenance(self):
        for path in REPORT.glob('*.json'):
            record=json.loads(path.read_text(encoding='utf-8-sig'))
            if 'logSha256' in record:
                self.assertEqual(hashlib.sha256(path.with_suffix('.log').read_bytes()).hexdigest(),record['logSha256'].lower())
        build=ROOT/'archive/radv-xclipse940/build-shader-add1-20260907-01'
        record=json.loads((build/'build-manifest.json').read_text(encoding='utf-8-sig'))
        digest=hashlib.sha256((build/'sgpu-shader-probe').read_bytes()).hexdigest()
        self.assertEqual(digest,record['artifact']['Hash'].lower())
        self.assertIn(digest,log('identity'))
        vendor=ROOT/'archive/radv-xclipse940/build-reference-add1-20260907-01'
        record=json.loads((vendor/'manifest.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(record['outputIndex'],16)
        self.assertTrue(record['addOne'])
        self.assertIn('OpIAdd',(vendor/'reference.spvasm').read_text())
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
