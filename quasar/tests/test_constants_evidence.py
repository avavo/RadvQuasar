"""Observed compact/literal boundary and bounded construction evidence."""
import hashlib
import importlib.util
import json
from pathlib import Path
import struct
import unittest
from test_program_evidence import words
from test_shader_evidence import opcodes

ROOT = Path(__file__).resolve().parents[2]
REPORT = ROOT / 'data/devices/SM-S926B/2026-09-07-constants-01'
NAME = 'cs-001-map-009-h10-va100040000.bin'
GENERATOR = ROOT / 'quasar/tools/sgpu-constant-template.py'
spec = importlib.util.spec_from_file_location('constant_template', GENERATOR)
template = importlib.util.module_from_spec(spec)
spec.loader.exec_module(template)

def log(name):
    return (REPORT / (name + '.log')).read_text(encoding='utf-8-sig')

class ConstantsEvidence(unittest.TestCase):
    def test_native_boundary(self):
        base = (ROOT / 'data/devices/SM-S926B/2026-09-07-add2-01/capture-add2' / NAME).read_bytes()
        small = (REPORT / 'capture64' / NAME).read_bytes()
        large = (REPORT / 'capture65' / NAME).read_bytes()
        self.assertEqual([len(x) for x in [base, small, large]], [65536]*3)
        self.assertEqual([(i,a,b) for i,(a,b) in enumerate(zip(base,small)) if a!=b], [(0x0d,0x82,0xc0)])
        self.assertEqual(struct.unpack_from('<II', large, 0x0c), (0x8000ff02,65))
        self.assertEqual(large[0x14:0x138],small[0x10:0x134])
        self.assertEqual(small[0x140:],large[0x140:])

    def test_hardware_effects(self):
        for name, addend, value in [('submit64',64,0x13579bdf),('wrap64',64,0xffffffc0),
                                     ('submit65',65,0x13579bdf),('wrap65',65,0xffffffbf),
                                     ('constructed65',65,0x2468ace0)]:
            text = log(name)
            expected = (value+addend)&0xffffffff
            self.assertIn(f'expected_addend={addend}',text)
            self.assertIn(f'input=0x{value:08x} expected=0x{expected:08x}',text)
            self.assertIn(f'readback=0x{expected:08x} expected=0x{expected:08x} changed_words=1 bad_guards=0',text)
            self.assertIn('result=PASS status=0 fence_completed=1 memory_effect_verified=1',text)
            for state in ['fault_count=0','hangs=0 reset=0 flags=0x0','state2_flags=0x0']:
                self.assertEqual(text.count(state),2)
            ib = words(text)
            self.assertEqual([ib[i+1] for i,x in enumerate(ib[:-1]) if x==0x242],[value])
            self.assertNotIn(0x37,list(opcodes(text)))
        self.assertIn('/constructed/add65.bin',log('constructed65'))

    def test_state_and_controls(self):
        baseline = words(log('baseline2'))
        self.assertEqual(len(baseline),256)
        for number in [64,65]:
            self.assertEqual(baseline,words(log(f'submit{number}')))
            self.assertIn('vendor_shader=PASS independent_driver=0',log(f'vendor{number}'))
            self.assertIn('prepared=PASS CS_not_called',log(f'prepare{number}'))
            text = log(f'no-dispatch{number}')
            self.assertIn('no_dispatch_control=PASS',text)
            self.assertIn('changed_words=0 bad_guards=0',text)
            self.assertIn('fence_completed=1 memory_effect_verified=0',text)
            self.assertNotIn(0x15,list(opcodes(text)))

    def test_capture_and_build_provenance(self):
        for path in REPORT.glob('*.json'):
            record = json.loads(path.read_text(encoding='utf-8-sig'))
            if 'logSha256' in record:
                self.assertEqual(hashlib.sha256(path.with_suffix('.log').read_bytes()).hexdigest(),record['logSha256'].lower())
        for number in [64,65]:
            program = (REPORT / f'capture{number}' / NAME).read_bytes()
            self.assertIn(hashlib.sha256(program).hexdigest(),log(f'identity{number}'))
            build = ROOT / f'archive/radv-xclipse940/build-reference-add{number}-20260907-01'
            record = json.loads((build/'manifest.json').read_text(encoding='utf-8-sig'))
            self.assertEqual(record['addConstant'],number)
            self.assertEqual(record['outputIndex'],16)
            for entry in record['files']:
                path = build / entry['Path'].replace('\\','/').split('/')[-1]
                self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(),entry['Hash'].lower())
        build = ROOT/'archive/radv-xclipse940/build-shader-constants-20260907-01'
        record = json.loads((build/'build-manifest.json').read_text(encoding='utf-8-sig'))
        digest = hashlib.sha256((build/'sgpu-shader-probe').read_bytes()).hexdigest()
        self.assertEqual(digest,record['artifact']['Hash'].lower())
        self.assertIn(digest,log('identity65'))

    def test_construction_matches_all_observed_programs(self):
        base = ROOT/'data/devices/SM-S926B'
        source = (base/'2026-09-07-add2-01/capture-add2'/NAME).read_bytes()
        captures = {1:base/'2026-09-07-add1-01/capture-add1'/NAME,
                    2:base/'2026-09-07-add2-01/capture-add2'/NAME,
                    64:REPORT/'capture64'/NAME,65:REPORT/'capture65'/NAME}
        record = json.loads((REPORT/'constructed/manifest.json').read_text())
        snapshot = REPORT/'constructed/generator-snapshot.py'
        self.assertEqual(record['generator_sha256'],hashlib.sha256(snapshot.read_bytes()).hexdigest())
        for constant, path in captures.items():
            produced = template.construct(source,constant)
            self.assertEqual(produced,path.read_bytes())
            self.assertEqual(produced,(REPORT/f'constructed/add{constant}.bin').read_bytes())

    def test_construction_rejects_unobserved_constants_and_sources(self):
        source = (ROOT/'data/devices/SM-S926B/2026-09-07-add2-01/capture-add2'/NAME).read_bytes()
        for constant in [0,3,63,67,0xffffffff]:
            with self.assertRaises(ValueError):
                template.construct(source,constant)
        damaged = bytearray(source)
        damaged[0] ^= 1
        for data in [bytes(damaged),source[:-4]]:
            with self.assertRaises(ValueError):
                template.construct(data,65)

if __name__ == '__main__':
    unittest.main()
