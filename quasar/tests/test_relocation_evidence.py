"""Audit the bounded hardware relocation experiments; not a host GPU test."""
import hashlib
import json
from pathlib import Path
import unittest
from test_shader_evidence import opcodes

ROOT=Path(__file__).resolve().parents[2]
REPORT=ROOT/'data/devices/SM-S926B/2026-09-07-relocation-01'

def log(name):
    return (REPORT/(name+'.log')).read_text(encoding='utf-8-sig')

class RelocationEvidence(unittest.TestCase):
    def test_hashes(self):
        for p in REPORT.glob('*.json'):
            if p.name=='artifacts.json': continue
            record=json.loads(p.read_text(encoding='utf-8-sig'))
            self.assertEqual(hashlib.sha256(p.with_suffix('.log').read_bytes()).hexdigest(),record['logSha256'].lower())

    def test_six_positive_submits(self):
        for name in ['baseline','submit-low','submit-high','descriptor-submit','constructed-submit','combined-submit']:
            text=log(name)
            self.assertIn('result=PASS status=0 fence_completed=1 memory_effect_verified=1',text)
            self.assertIn('changed_words=1 bad_guards=0',text)
            self.assertEqual(text.count('fault_count=0'),2)
            self.assertEqual(text.count('hangs=0 reset=0'),2)
            self.assertEqual(list(opcodes(text)).count(0x15),1)
            self.assertNotIn(0x37,list(opcodes(text)))

    def test_address_encoding(self):
        for name,va,descriptor in [('submit-low','0x300180000','00180000,00000003'),
                                  ('submit-high','0x400180000','00180000,00000004')]:
            text=log(name)
            self.assertIn(f'role=output handle=2 va={va}',text)
            self.assertIn(f'descriptor={descriptor},00010000,30014fac',text)
        self.assertIn('descriptor_va=0x100150000 user_data3=0x00150000',log('descriptor-submit'))

    def test_constructed_without_snapshot(self):
        for name in ['constructed-submit','combined-submit']:
            text=log(name)
            self.assertIn('descriptor_source=constructed_16_bytes rest_zero=1',text)
            self.assertNotIn('reference=SGPU_DESCRIPTOR_BO',text)
        text=log('combined-submit')
        self.assertIn('role=output handle=2 va=0x400180000',text)
        self.assertIn('descriptor_va=0x100150000',text)

    def test_negative_control(self):
        text=log('combined-no-dispatch')
        self.assertIn('no_dispatch_control=PASS',text)
        self.assertIn('changed_words=0 bad_guards=0',text)
        self.assertIn('fence_completed=1 memory_effect_verified=0',text)
        self.assertNotIn(0x15,list(opcodes(text)))

    def test_builds(self):
        for suffix in ['01','02','03']:
            d=ROOT/f'archive/radv-xclipse940/build-shader-reloc-20260907-{suffix}'
            m=json.loads((d/'build-manifest.json').read_text(encoding='utf-8-sig'))
            self.assertEqual(hashlib.sha256((d/'sgpu-shader-probe').read_bytes()).hexdigest(),m['artifact']['Hash'].lower())

if __name__=='__main__': unittest.main()
