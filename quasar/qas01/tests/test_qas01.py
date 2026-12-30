import unittest
from quasar.qas01.telemetry import collect_thermal, collect_devfreq, collect_power_supply
from quasar.qas01.analyzer import analyze
from quasar.qas01.profiles import recommend
from quasar.qas01.controller import run
class QAS01Tests(unittest.TestCase):
 def test_thermal_millidegrees(self):
  import tempfile, pathlib
  with tempfile.TemporaryDirectory() as d:
   z=pathlib.Path(d)/"thermal_zone0"; z.mkdir()
   (z/"temp").write_text("42500"); (z/"type").write_text("gpu-thermal")
   r=collect_thermal(d)
   self.assertEqual(r[0]["temperature_c"],42.5)
   self.assertEqual(r[0]["quality"],"measured")
 def test_devfreq_values(self):
  import tempfile, pathlib
  with tempfile.TemporaryDirectory() as d:
   x=pathlib.Path(d)/"gpu"; x.mkdir()
   (x/"cur_freq").write_text("500000000")
   (x/"available_frequencies").write_text("200000000 500000000")
   r=collect_devfreq(d)
   self.assertEqual(r[0]["current_hz"],500000000)
   self.assertEqual(len(r[0]["available_hz"]),2)
 def test_analyzer_does_not_claim_throttling(self):
  r=analyze({"thermal_zones":[{"temperature_c":45}],"devfreq":[]})
  self.assertEqual(r["throttling_status"],"not-determined")
  self.assertEqual(r["fps_status"],"not-measured")
 def test_profile_is_recommendation_only(self):
  r=recommend("Performance",{"thermal_zones":[]})
  self.assertEqual(r["mode"],"recommendation-only")
  self.assertIn("No frequency",r["recommendations"][1])
 def test_invalid_profile_rejected(self):
  with self.assertRaises(ValueError): recommend("Turbo",{})
 def test_controller_read_only(self):
  r=run(sys_root="/path/that/does/not/exist",include_android_service=False)
  self.assertFalse(r["control_actions"]["performed"])

 def test_power_measurement_is_tagged(self):
  import tempfile, pathlib
  from quasar.qas01.telemetry import collect_power_supply
  with tempfile.TemporaryDirectory() as d:
   b=pathlib.Path(d)/"battery"; b.mkdir()
   (b/"type").write_text("Battery")
   (b/"voltage_now").write_text("4000000")
   (b/"current_now").write_text("500000")
   r=collect_power_supply(d)
   self.assertAlmostEqual(r[0]["power_w_estimated"],2.0)
   self.assertEqual(r[0]["power_quality"],"estimated")
 def test_frequency_drop_is_observation_not_throttle_claim(self):
  old={"devfreq":[{"device":"gpu","current_hz":700000000}]}
  now={"thermal_zones":[{"temperature_c":50}],
       "devfreq":[{"device":"gpu","current_hz":500000000}]}
  r=analyze(now,old)
  self.assertEqual(len(r["observed_frequency_decreases"]),1)
  self.assertEqual(r["throttling_status"],"not-determined")


 def test_session_sampler_does_not_temperature_gate(self):
  from quasar.qas01.session import collect_session
  calls=[]
  def fake_provider(**kwargs):
   calls.append(1)
   return {"thermal_zones":[{"temperature_c":99.0}],"devfreq":[]}
  r=collect_session(samples=3,interval_seconds=0,provider=fake_provider)
  self.assertEqual(len(calls),3)
  self.assertEqual(r["sample_count"],3)
  self.assertIn("no thermal or battery auto-stop",r["sampling_policy"])


 def test_cpu_frequency_policy(self):
  import tempfile, pathlib
  from quasar.qas01.telemetry import collect_cpu_frequencies
  with tempfile.TemporaryDirectory() as d:
   p=pathlib.Path(d)/"cpufreq/policy0"; p.mkdir(parents=True)
   (p/"scaling_cur_freq").write_text("1800000")
   (p/"cpuinfo_min_freq").write_text("300000")
   (p/"cpuinfo_max_freq").write_text("3000000")
   r=collect_cpu_frequencies(d)
   self.assertEqual(r[0]["current_khz"],1800000)


 def test_cpu_frequency_decrease_is_reported(self):
  old={"cpu_frequencies":[{"policy":"policy0","current_khz":2400000}]}
  now={"thermal_zones":[],"devfreq":[],"cpu_frequencies":[{"policy":"policy0","current_khz":1200000}]}
  r=analyze(now,old)
  self.assertEqual(len(r["observed_cpu_frequency_decreases"]),1)


 def test_session_analyzes_frequency_changes(self):
  from quasar.qas01.session import collect_session
  items=iter([
   {"thermal_zones":[{"temperature_c":40}],"devfreq":[{"device":"gpu","current_hz":600000000}]},
   {"thermal_zones":[{"temperature_c":42}],"devfreq":[{"device":"gpu","current_hz":400000000}]}
  ])
  r=collect_session(samples=2,interval_seconds=0,provider=lambda **kw: next(items))
  self.assertEqual(len(r["analyses"][1]["observed_frequency_decreases"]),1)

if __name__=="__main__": unittest.main()
