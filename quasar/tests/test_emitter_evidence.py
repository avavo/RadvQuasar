"""C emitter bytes produced on Android and self-contained GPU submission."""
import hashlib
import json
from pathlib import Path
import unittest
from test_shader_evidence import opcodes

ROOT=Path(__file__).resolve().parents[2]
REPORT=ROOT/'data/devices/SM-S926B/2026-09-07-emitter-01'
def log(name): return (REPORT/(name+'.log')).read_text(encoding='utf-8-sig')

class EmitterEvidence(unittest.TestCase):
    def test_android_emission_matches_compiler(self):
        captures={1:'2026-09-07-add1-01/capture-add1',2:'2026-09-07-add2-01/capture-add2',
                  64:'2026-09-07-constants-01/capture64',65:'2026-09-07-constants-01/capture65',
                  66:'2026-09-07-add66-01/capture66'}
        for number,folder in captures.items():
            reference=ROOT/'data/devices/SM-S926B'/folder/'cs-001-map-009-h10-va100040000.bin'
            self.assertEqual((REPORT/f'emitted{number}.bin').read_bytes(),reference.read_bytes())
            self.assertIn('prepared=PASS CS_not_called',log(f'prepare{number}'))
            self.assertIn(f'program_source=emitted constant={number} bytes=65536 emitter_rc=0 capture_file_opened=0',log(f'prepare{number}'))

    def test_self_contained_gpu_effects(self):
        for name,expected in [('submit65','13579c20'),('submit1','13579be0'),('submit66','2468ad22'),('wrap66','00000000')]:
            text=log(name)
            self.assertIn('result=PASS status=0 fence_completed=1 memory_effect_verified=1',text)
            self.assertIn(f'readback=0x{expected} expected=0x{expected} changed_words=1 bad_guards=0',text)
            self.assertIn('program_source=emitted',text)
            self.assertIn('descriptor_source=constructed_16_bytes rest_zero=1',text)
            self.assertNotIn('reference=SGPU_',text)
            command=json.loads((REPORT/(name+'.json')).read_text(encoding='utf-8-sig'))['command']
            self.assertIn('SGPU_SHADER_BO=/does-not-exist',command)
            self.assertIn('SGPU_DESCRIPTOR_BO=/does-not-exist',command)
            for state in ['fault_count=0','hangs=0 reset=0 flags=0x0','state2_flags=0x0']:
                self.assertEqual(text.count(state),2)
            self.assertNotIn(0x37,list(opcodes(text)))

    def test_rejection_and_negative_control(self):
        text=log('unsupported-zero')
        self.assertIn('emitter_rc=-22',text)
        self.assertIn('result=FAIL status=-22 fence_completed=0',text)
        self.assertNotIn('op=CS_SUBMIT',text)
        self.assertIn('no_dispatch_control=PASS',log('no-dispatch'))
        self.assertIn('changed_words=0 bad_guards=0',log('no-dispatch'))
        self.assertNotIn(0x15,list(opcodes(log('no-dispatch'))))

    def test_provenance(self):
        for path in REPORT.glob('*.json'):
            record=json.loads(path.read_text(encoding='utf-8-sig'))
            if 'logSha256' in record:
                self.assertEqual(hashlib.sha256(path.with_suffix('.log').read_bytes()).hexdigest(),record['logSha256'].lower())
        build=ROOT/'archive/radv-xclipse940/build-shader-emitter-20260907-01'
        record=json.loads((build/'build-manifest.json').read_text(encoding='utf-8-sig'))
        digest=hashlib.sha256((build/'sgpu-shader-probe').read_bytes()).hexdigest()
        self.assertEqual(digest,record['artifact']['Hash'].lower())
        self.assertIn(digest,log('identity'))
        for name in ['sgpu_program.c','sgpu_program.h']:
            entries=[entry for entry in record['inputs'] if entry['Path'].replace('\\','/').endswith('/'+name)]
            self.assertEqual(len(entries),1)
            self.assertEqual(hashlib.sha256((build/name).read_bytes()).hexdigest(),entries[0]['Hash'].lower())

if __name__=='__main__': unittest.main()
