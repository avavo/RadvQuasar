"""Third captured native displacement point, audited against hardware logs."""
import hashlib
import json
import unittest
from pathlib import Path
from test_program_evidence import words
from test_shader_evidence import opcodes

ROOT=Path(__file__).resolve().parents[2]
REPORT=ROOT/'data/devices/SM-S926B/2026-09-07-index32-01'
def log(name): return (REPORT/(name+'.log')).read_text(encoding='utf-8-sig')

class Index32Evidence(unittest.TestCase):
    def test_three_native_points(self):
        base=ROOT/'data/devices/SM-S926B'
        name='cs-001-map-009-h10-va100040000.bin'
        original=(base/'2026-09-07-shader-01/capture-03'/name).read_bytes()
        for folder, index in [('2026-09-07-index17-01/capture-17',17),('2026-09-07-index32-01/capture-32',32)]:
            variant=(base/folder/name).read_bytes()
            self.assertEqual(len(variant),65536)
            self.assertEqual([(i,a,b) for i,(a,b) in enumerate(zip(original,variant)) if a!=b],[(0x20,0x40,index*4)])

    def test_provenance(self):
        for path in REPORT.glob('*.json'):
            record=json.loads(path.read_text(encoding='utf-8-sig'))
            if 'logSha256' in record:
                self.assertEqual(hashlib.sha256(path.with_suffix('.log').read_bytes()).hexdigest(),record['logSha256'].lower())
        build=ROOT/'archive/radv-xclipse940/build-shader-index32-20260907-01'
        record=json.loads((build/'build-manifest.json').read_text(encoding='utf-8-sig'))
        digest=hashlib.sha256((build/'sgpu-shader-probe').read_bytes()).hexdigest()
        self.assertEqual(digest,record['artifact']['Hash'].lower())
        self.assertIn(digest,log('identity'))
        program=REPORT/'capture-32/cs-001-map-009-h10-va100040000.bin'
        self.assertIn(hashlib.sha256(program.read_bytes()).hexdigest(),log('identity'))
        vendor=ROOT/'archive/radv-xclipse940/build-reference-index32-20260907-01'
        manifest=json.loads((vendor/'manifest.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(manifest['outputIndex'],32)
        for entry in manifest['files']:
            path=vendor/entry['Path'].replace('\\','/').split('/')[-1]
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(),entry['Hash'].lower())

    def test_effects_and_identical_ib(self):
        self.assertIn('vendor_shader=PASS independent_driver=0',log('vendor-index32'))
        self.assertIn('vkWaitForFences(device,1,&fence,VK_TRUE,2000000000) result=0',log('vendor-index32'))
        for name in ['baseline16','submit32','repeat32']:
            text=log(name)
            self.assertIn('result=PASS status=0 fence_completed=1 memory_effect_verified=1',text)
            self.assertIn('changed_words=1 bad_guards=0',text)
            self.assertEqual(text.count('fault_count=0'),2)
            self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'),2)
            self.assertEqual(text.count('state2_flags=0x0'),2)
            self.assertNotIn(0x37,list(opcodes(text)))
        self.assertIn('target_va=0x300080080',log('submit32'))
        self.assertIn('readback=0x13579bdf expected=0x13579bdf',log('submit32'))
        self.assertIn('readback=0x2468ace0 expected=0x2468ace0',log('repeat32'))
        self.assertEqual(len(words(log('baseline16'))),256)
        self.assertEqual(words(log('baseline16')),words(log('submit32')))

    def test_controls(self):
        self.assertIn('prepared=PASS CS_not_called',log('prepare'))
        text=log('no-dispatch32')
        self.assertIn('no_dispatch_control=PASS',text)
        self.assertIn('changed_words=0 bad_guards=0',text)
        self.assertIn('fence_completed=1 memory_effect_verified=0',text)
        self.assertNotIn(0x15,list(opcodes(text)))

if __name__=='__main__': unittest.main()
