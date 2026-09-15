"""Bounded native-code/output-index correlation from saved hardware evidence."""
import hashlib
import json
import struct
import unittest
from pathlib import Path
from test_program_evidence import words
from test_shader_evidence import opcodes

ROOT=Path(__file__).resolve().parents[2]
REPORT=ROOT/'data/devices/SM-S926B/2026-09-07-index17-01'
def log(name): return (REPORT/(name+'.log')).read_text(encoding='utf-8-sig')

class IndexEvidence(unittest.TestCase):
    def test_native_delta(self):
        name='cs-001-map-009-h10-va100040000.bin'
        original=(ROOT/'data/devices/SM-S926B/2026-09-07-shader-01/capture-03'/name).read_bytes()
        variant=(REPORT/'capture-17'/name).read_bytes()
        self.assertEqual(len(original),65536)
        self.assertEqual(len(variant),65536)
        self.assertEqual([(i,a,b) for i,(a,b) in enumerate(zip(original,variant)) if a!=b],[(0x20,0x40,0x44)])
        self.assertEqual(struct.unpack_from('<I',variant,0x20)[0],0xe0684044)
        self.assertEqual(hashlib.sha256(variant).hexdigest(),'96b5ec410855285bbfcd396a8d933d41653b3c685b3d634a14a0de3d86eaa268')

    def test_provenance(self):
        for path in REPORT.glob('*.json'):
            record=json.loads(path.read_text(encoding='utf-8-sig'))
            if 'logSha256' in record:
                self.assertEqual(hashlib.sha256(path.with_suffix('.log').read_bytes()).hexdigest(),record['logSha256'].lower())
        build=ROOT/'archive/radv-xclipse940/build-shader-index17-20260907-01'
        record=json.loads((build/'build-manifest.json').read_text(encoding='utf-8-sig'))
        digest=hashlib.sha256((build/'sgpu-shader-probe').read_bytes()).hexdigest()
        self.assertEqual(digest,record['artifact']['Hash'].lower())
        self.assertIn(digest,log('identity'))
        vendor=ROOT/'archive/radv-xclipse940/build-reference-index17-20260907-01'
        record=json.loads((vendor/'manifest.json').read_text(encoding='utf-8-sig'))
        self.assertEqual(record['outputIndex'],17)
        for entry in record['files']:
            path=vendor/entry['Path'].replace('\\','/').split('/')[-1]
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(),entry['Hash'].lower())

    def test_vendor_and_independent(self):
        self.assertIn('vendor_shader=PASS independent_driver=0',log('vendor-index17'))
        self.assertIn('vkWaitForFences(device,1,&fence,VK_TRUE,2000000000) result=0',log('vendor-index17'))
        for name, index, value in [('baseline16-submit',16,'13579bdf'),('index17-submit',17,'13579bdf'),('index17-repeat',17,'2468ace0')]:
            text=log(name)
            self.assertIn(f'target_index={index}',text)
            self.assertIn(f'target_va=0x{0x300080000+index*4:x}',text)
            self.assertIn(f'readback=0x{value} expected=0x{value} changed_words=1 bad_guards=0',text)
            self.assertIn('fence_completed=1 memory_effect_verified=1',text)
            self.assertEqual(text.count('fault_count=0'),2)
            self.assertEqual(text.count('hangs=0 reset=0 flags=0x0'),2)
            self.assertEqual(text.count('state2_flags=0x0'),2)
            self.assertNotIn(0x37,list(opcodes(text)))

    def test_identical_ib(self):
        baseline=words(log('baseline16-submit'))
        self.assertEqual(len(baseline),256)
        self.assertEqual(baseline,words(log('index17-submit')))

    def test_controls(self):
        self.assertIn('prepared=PASS CS_not_called',log('index17-prepare'))
        text=log('index17-no-dispatch')
        self.assertIn('no_dispatch_control=PASS',text)
        self.assertIn('changed_words=0 bad_guards=0',text)
        self.assertIn('fence_completed=1 memory_effect_verified=0',text)
        self.assertNotIn(0x15,list(opcodes(text)))

if __name__=='__main__': unittest.main()
