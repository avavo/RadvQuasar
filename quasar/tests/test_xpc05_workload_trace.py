try:
    from ._trace_temp import trace_temp
except ImportError:
    from _trace_temp import trace_temp

import importlib.util,json,pathlib,tempfile,unittest
P=pathlib.Path(__file__).parents[1]/'scripts/analyze-xpc05-workload-trace.py'
s=importlib.util.spec_from_file_location('xpc05',P); m=importlib.util.module_from_spec(s); s.loader.exec_module(m)
def ev(event,t,job='j1',queue='q'):
 return {'schema':'quasar.xpc05','version':1,'event':event,'monotonic_ns':t,'process':'p','device':'d','queue':queue,'job_id':job}
class Tests(unittest.TestCase):
 def runtrace(self,rows):
  with trace_temp('w+',encoding='utf8') as f:
   for x in rows:f.write(json.dumps(x)+'\n')
   f.flush(); return m.analyze(f.name)
 def test_duration_and_gap(self):
  r=self.runtrace([ev('job_begin',10),ev('job_end',30),ev('job_begin',50,'j2'),ev('job_end',90,'j2')])
  self.assertFalse(r['errors']); self.assertEqual(r['job_duration']['count'],2); self.assertEqual(r['queues']['p/d/q']['inter_job_gap']['max_ns'],20)
 def test_orphan_and_unclosed(self):
  r=self.runtrace([ev('job_end',10),ev('job_begin',20,'j2')])
  self.assertTrue(any('orphan' in x for x in r['errors'])); self.assertTrue(any('unclosed' in x for x in r['errors']))
 def test_invalid_timestamp(self): self.assertTrue(self.runtrace([ev('job_begin',-1)])['errors'])
 def test_transition_only_no_fake_utilization(self):
  r=self.runtrace([ev('queue_busy',10),ev('queue_idle',20)])
  self.assertNotIn('gpu_utilization',r); self.assertEqual(r['queue_transitions']['p/d/q']['busy_transitions'],1)
if __name__=='__main__': unittest.main()
