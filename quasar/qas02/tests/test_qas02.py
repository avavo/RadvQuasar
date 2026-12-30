import json, tempfile, unittest
from pathlib import Path
from quasar.qas02.analyzer import analyze_shader, analyze_nir_text, SPIRV_MAGIC
from quasar.qas02.cache import ShaderCache
from quasar.qas02.scheduler import CompilationScheduler
from quasar.qas02.profiler import CompilationProfiler
from quasar.qas02.controller import ShaderIntelligenceController
from quasar.qas02.aco_telemetry import load_records, summarize

class AnalyzerTests(unittest.TestCase):
    def test_spirv_header_and_instructions(self):
        import struct
        words=[SPIRV_MAGIC,0x00010000,0,8,0,(4<<16)|15,0,1,0x6e69616d]
        r=analyze_shader(struct.pack('<'+'I'*len(words),*words))
        self.assertEqual(r['format'],'SPIR-V'); self.assertEqual(r['instruction_count'],1); self.assertEqual(r['entry_points'][0]['name'],'main')
    def test_bad_stream(self):
        import struct
        words=[SPIRV_MAGIC,0x10000,0,4,0,(0<<16)|15]
        self.assertEqual(analyze_shader(struct.pack('<'+'I'*len(words),*words))['validity'],'malformed-instruction-stream')
    def test_nir_text_heuristic(self):
        r=analyze_nir_text('%1 = load_const (1)\n%2 = iadd %1, %1\n')
        self.assertEqual(r['instruction_estimate'],2); self.assertFalse(r['transformations_applied'])

class CacheTests(unittest.TestCase):
    def test_roundtrip_and_namespace(self):
        with tempfile.TemporaryDirectory() as d:
            c=ShaderCache(d); shader=b'spirv'; c.put(shader,b'compiled','opts','v1')
            self.assertEqual(c.get(shader,'opts','v1'),b'compiled'); self.assertIsNone(c.get(shader,'opts','v2'))
            self.assertEqual(c.stats()['hits'],1); self.assertEqual(c.stats()['misses'],1)
    def test_capacity_evicts_oldest(self):
        with tempfile.TemporaryDirectory() as d:
            c=ShaderCache(d,max_bytes=700)
            c.put(b'a',b'x'*200); c.put(b'b',b'y'*200)
            self.assertLessEqual(c.stats()['bytes'],700)

    def test_corruption_evicted(self):
        with tempfile.TemporaryDirectory() as d:
            c=ShaderCache(d); key=c.put(b'a',b'b'); p=Path(d)/(key+'.json'); p.write_text('[]')
            self.assertIsNone(c.get(b'a')); self.assertEqual(c.stats()['corruptions'],1); self.assertFalse(p.exists())

class SchedulerTests(unittest.TestCase):
    def test_priority_and_bound(self):
        s=CompilationScheduler(2,2); self.assertTrue(s.submit('low',priority=0)); self.assertTrue(s.submit('high',priority=4)); self.assertFalse(s.submit('overflow'))
        self.assertEqual(s.take().shader_key,'high'); s.complete(); self.assertEqual(s.stats()['rejected'],1)
    def test_thermal_admission(self):
        s=CompilationScheduler(4,8,80); snap={'thermal_zones':[{'temperature_c':85}]}
        self.assertEqual(s.thermal_policy(snap)['workers'],1); self.assertEqual(s.thermal_policy({'thermal_zones':[{'temperature_c':40}]})['workers'],4)

class ProfilerTests(unittest.TestCase):
    def test_metrics(self):
        p=CompilationProfiler(); p.record(.2,success=False,recompile=True,cpu_seconds=.1,queue_latency_seconds=.05)
        r=p.report(); self.assertEqual(r['shaders_processed'],1); self.assertEqual(r['compile_failures'],1); self.assertEqual(r['recompilations'],1)

class AcoTelemetryTests(unittest.TestCase):
    def test_existing_sample_ingestion(self):
        sample=Path(__file__).parents[2]/'tests'/'data'/'aco-telemetry.sample.jsonl'
        r=summarize(load_records(str(sample)))
        self.assertEqual(r['records_valid'],2); self.assertEqual(r['unique_shader_hashes'],2)
        self.assertIsNotNone(r['reported_callback_interval_mean_ms'])

class ControllerTests(unittest.TestCase):
    def test_composition(self):
        with tempfile.TemporaryDirectory() as d:
            c=ShaderIntelligenceController(d); self.assertTrue(c.enqueue(b'abc')); self.assertEqual(c.report()['scheduler']['pending'],1)
            self.assertEqual(c.store(b's',b'a'),c.store(b's',b'a'))

if __name__=='__main__': unittest.main()
