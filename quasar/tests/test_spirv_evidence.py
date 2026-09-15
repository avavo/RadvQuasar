"""SPIR-V frontend execution, normalization, and pre-GPU rejection evidence."""
import hashlib
import json
from pathlib import Path
import struct
import unittest
from test_program_evidence import words
from test_shader_evidence import opcodes

ROOT=Path(__file__).resolve().parents[2]
REPORT=ROOT/'data/devices/SM-S926B/2026-09-07-spirv-01'
def log(name): return (REPORT/(name+'.log')).read_text(encoding='utf-8-sig')
def spv_ops(data):
    module=struct.unpack('<%dI'%(len(data)//4),data)
    at=5
    while at<len(module):
        count=module[at]>>16
        yield module[at]&65535,module[at+1:at+count]
        at+=count

class SpirvEvidence(unittest.TestCase):
    def test_normalization_and_native_bytes(self):
        original=(ROOT/'archive/radv-xclipse940/build-reference-add66-20260907-01/reference.spv').read_bytes()
        compact=(REPORT/'fixtures/compact66.spv').read_bytes()
        self.assertNotEqual(original,compact)
        self.assertNotEqual([p for op,p in spv_ops(original) if op==61],
                            [p for op,p in spv_ops(compact) if op==61])
        self.assertNotIn(5,[op for op,p in spv_ops(compact)])
        native=(ROOT/'data/devices/SM-S926B/2026-09-07-add66-01/capture66/cs-001-map-009-h10-va100040000.bin').read_bytes()
        self.assertEqual((REPORT/'program66.bin').read_bytes(),native)
        self.assertEqual((REPORT/'compact66.bin').read_bytes(),native)

    def test_actual_gpu_execution(self):
        for name,value,expected in [('submit66',0x13579bdf,0x13579c21),('compact-submit',0x2468ace0,0x2468ad22),
                                     ('wrap66',0xffffffbe,0),('submit1',0x13579bdf,0x13579be0)]:
            text=log(name)
            self.assertIn('spirv_parse_rc=0 gpu_opened=0',text)
            self.assertIn('program_source=spirv',text)
            self.assertNotIn('reference=SGPU_',text)
            self.assertIn(f'readback=0x{expected:08x} expected=0x{expected:08x} changed_words=1 bad_guards=0',text)
            self.assertIn('result=PASS status=0 fence_completed=1 memory_effect_verified=1',text)
            for state in ['fault_count=0','hangs=0 reset=0 flags=0x0','state2_flags=0x0']:
                self.assertEqual(text.count(state),2)
            ib=words(text)
            self.assertEqual([ib[i+1] for i,x in enumerate(ib[:-1]) if x==0x242],[value])
            self.assertNotIn(0x37,list(opcodes(text)))

    def test_rejections_before_gpu(self):
        for name in ['subtract','binding1','local2','index17','constant67','bad-magic','bad-word-count','missing-store','extra-store','truncated']:
            text=log('final-reject-'+name)
            self.assertRegex(text,r'spirv_parse_rc=-(22|95) gpu_opened=0')
            self.assertNotIn('op=INFO',text)
            self.assertNotIn('CTX_ALLOC',text)
            self.assertNotIn('CS_SUBMIT',text)
            record=json.loads((REPORT/f'final-reject-{name}.json').read_text(encoding='utf-8-sig'))
            self.assertEqual(record['exitCode'],1)

    def test_supported_modules_and_negative_dispatch(self):
        for number in [1,2,64,65]:
            text=log(f'parse{number}')
            self.assertIn(f'shader_ir=push_u32_add_store constant={number} index=16 local=1,1,1',text)
            self.assertIn('prepared=PASS CS_not_called',text)
        self.assertIn('prepared=PASS CS_not_called',log('final-prepare'))
        text=log('no-dispatch')
        self.assertIn('no_dispatch_control=PASS',text)
        self.assertIn('changed_words=0 bad_guards=0',text)
        self.assertIn('fence_completed=1 memory_effect_verified=0',text)
        self.assertNotIn(0x15,list(opcodes(text)))

    def test_log_build_and_fixture_provenance(self):
        for path in REPORT.glob('*.json'):
            record=json.loads(path.read_text(encoding='utf-8-sig'))
            if 'logSha256' in record:
                self.assertEqual(hashlib.sha256(path.with_suffix('.log').read_bytes()).hexdigest(),record['logSha256'].lower())
        for suffix in ['01','02']:
            build=ROOT/f'archive/radv-xclipse940/build-shader-spirv-20260907-{suffix}'
            record=json.loads((build/'build-manifest.json').read_text(encoding='utf-8-sig'))
            digest=hashlib.sha256((build/'sgpu-shader-probe').read_bytes()).hexdigest()
            self.assertEqual(digest,record['artifact']['Hash'].lower())
            if suffix=='02': self.assertIn(digest,log('identity'))
            for name in ['sgpu_shader.c','sgpu_shader.h','sgpu_program.c','sgpu_program.h']:
                entry=next(e for e in record['inputs'] if e['Path'].replace('\\','/').endswith('/'+name))
                self.assertEqual(hashlib.sha256((build/name).read_bytes()).hexdigest(),entry['Hash'].lower())
        fixture_manifest=json.loads((REPORT/'fixtures/manifest.json').read_text())
        for fixture in fixture_manifest['fixtures']:
            self.assertEqual(hashlib.sha256((REPORT/'fixtures'/(fixture['name']+'.spv')).read_bytes()).hexdigest(),fixture['sha256'])
        self.assertIn(hashlib.sha256((REPORT/'fixtures/compact66.spv').read_bytes()).hexdigest(),log('identity'))

if __name__=='__main__': unittest.main()
