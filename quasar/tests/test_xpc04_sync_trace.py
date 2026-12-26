try:
    from ._trace_temp import trace_temp
except ImportError:
    from _trace_temp import trace_temp

import importlib.util, json, pathlib, tempfile, unittest
P=pathlib.Path(__file__).parents[1]/'scripts/analyze-xpc04-sync-trace.py'
s=importlib.util.spec_from_file_location('xpc04',P); m=importlib.util.module_from_spec(s); s.loader.exec_module(m)
def ev(event,t,seq='1'):
 return {'schema':'quasar.xpc04','version':1,'event':event,'monotonic_ns':t,'process':'p','device':'d','queue':'q','sequence':seq}
class Test(unittest.TestCase):
 def runtrace(self, rows):
  with trace_temp('w+',encoding='utf8') as f:
   for x in rows:f.write(json.dumps(x)+'\n')
   f.flush(); return m.analyze(f.name)
 def test_durations(self):
  r=self.runtrace([ev('submit_end',30),ev('submit_begin',10),ev('wait_begin',40),ev('wait_end',90)])
  self.assertEqual(r['submit_cpu']['max_ns'],20); self.assertEqual(r['wait_cpu']['max_ns'],50); self.assertFalse(r['errors'])
 def test_missing_and_reuse(self):
  r=self.runtrace([ev('submit_end',10),ev('submit_begin',20,'2')])
  self.assertTrue(any('orphan' in x for x in r['errors'])); self.assertTrue(any('unclosed' in x for x in r['errors']))
 def test_invalid_timestamp(self):
  x=ev('submit_begin',-1); r=self.runtrace([x]); self.assertTrue(r['errors'])
 def test_truncated_json(self):
  with trace_temp('w+',encoding='utf8') as f:
   f.write('{broken'); f.flush(); r=m.analyze(f.name)
  self.assertTrue(r['errors'])
if __name__=='__main__':unittest.main()
