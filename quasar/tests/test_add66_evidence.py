"""Observed literal variation and execution of locally constructed +66."""
import hashlib
import json
from pathlib import Path
import unittest
from test_constants_evidence import template
from test_program_evidence import words
from test_shader_evidence import opcodes

ROOT=Path(__file__).resolve().parents[2]
REPORT=ROOT/'data/devices/SM-S926B/2026-09-07-add66-01'
NAME='cs-001-map-009-h10-va100040000.bin'
def log(name): return (REPORT/(name+'.log')).read_text(encoding='utf-8-sig')

class Add66Evidence(unittest.TestCase):
    def test_literal_only_and_construction(self):
        base=ROOT/'data/devices/SM-S926B'
        a=(base/'2026-09-07-constants-01/capture65'/NAME).read_bytes()
        b=(REPORT/'capture66'/NAME).read_bytes()
        self.assertEqual([len(a),len(b)],[65536,65536])
        self.assertEqual([(i,x,y) for i,(x,y) in enumerate(zip(a,b)) if x!=y],[(0x10,65,66)])
        source=(base/'2026-09-07-add2-01/capture-add2'/NAME).read_bytes()
        self.assertEqual(template.construct(source,66),b)
        self.assertEqual((REPORT/'constructed/add66.bin').read_bytes(),b)

    def test_completion_arithmetic_and_inputs(self):
        for name,value,expected in [('constructed66',0x13579bdf,0x13579c21),('wrap66',0xffffffbe,0)]:
            text=log(name)
            self.assertIn(f'input=0x{value:08x} expected=0x{expected:08x}',text)
            self.assertIn(f'readback=0x{expected:08x} expected=0x{expected:08x} changed_words=1 bad_guards=0',text)
            self.assertIn('result=PASS status=0 fence_completed=1 memory_effect_verified=1',text)
            self.assertIn('/constructed/add66.bin',text)
            for state in ['fault_count=0','hangs=0 reset=0 flags=0x0','state2_flags=0x0']:
                self.assertEqual(text.count(state),2)
            ib=words(text)
            self.assertEqual([ib[i+1] for i,x in enumerate(ib[:-1]) if x==0x242],[value])
            self.assertNotIn(0x37,list(opcodes(text)))
        self.assertEqual(len(words(log('baseline65'))),256)
        self.assertEqual(words(log('baseline65')),words(log('constructed66')))

    def test_build_log_and_generator_provenance(self):
        for path in REPORT.glob('*.json'):
            record=json.loads(path.read_text(encoding='utf-8-sig'))
            if 'logSha256' in record:
                self.assertEqual(hashlib.sha256(path.with_suffix('.log').read_bytes()).hexdigest(),record['logSha256'].lower())
        vendor=ROOT/'archive/radv-xclipse940/build-reference-add66-20260907-01'
        record=json.loads((vendor/'manifest.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(record['addConstant'],66)
        for entry in record['files']:
            path=vendor/entry['Path'].replace('\\','/').split('/')[-1]
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(),entry['Hash'].lower())
        build=ROOT/'archive/radv-xclipse940/build-shader-add66-20260907-01'
        record=json.loads((build/'build-manifest.json').read_text(encoding='utf-8-sig'))
        digest=hashlib.sha256((build/'sgpu-shader-probe').read_bytes()).hexdigest()
        self.assertEqual(digest,record['artifact']['Hash'].lower())
        self.assertIn(digest,log('identity'))
        constructed=REPORT/'constructed'
        record=json.loads((constructed/'manifest.json').read_text())
        self.assertEqual(record['generator_sha256'],hashlib.sha256((constructed/'generator-snapshot.py').read_bytes()).hexdigest())
        for entry in record['outputs']:
            self.assertEqual(hashlib.sha256((constructed/entry['file']).read_bytes()).hexdigest(),entry['sha256'])
        self.assertIn(hashlib.sha256((REPORT/'capture66'/NAME).read_bytes()).hexdigest(),log('identity'))

    def test_vendor_and_negative_controls(self):
        self.assertIn('readback=13579c21 expected=13579c21 mismatches=0 vendor_shader=PASS',log('vendor66'))
        self.assertIn('prepared=PASS CS_not_called',log('prepare'))
        text=log('no-dispatch')
        self.assertIn('no_dispatch_control=PASS',text)
        self.assertIn('changed_words=0 bad_guards=0',text)
        self.assertIn('fence_completed=1 memory_effect_verified=0',text)
        self.assertNotIn(0x15,list(opcodes(text)))

if __name__=='__main__': unittest.main()
