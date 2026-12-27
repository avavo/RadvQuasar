#!/usr/bin/env python3
import json, os, pathlib, shlex, subprocess, tempfile
root=pathlib.Path(__file__).resolve().parents[2]
src=root/'quasar/src/quasar_aco_telemetry.c'; hdr=root/'quasar/include'; test=root/'quasar/tests/test_aco_telemetry.c'
with tempfile.TemporaryDirectory(prefix='quasar-aco-test-') as d:
 exe=pathlib.Path(d)/'test'; subprocess.run([*shlex.split(os.environ.get('CC','cc')),'-std=c11','-Wall','-Wextra','-Werror','-pthread','-I',str(hdr),str(src),str(test),'-o',str(exe)],check=True)
 out=pathlib.Path(d)/'telemetry.jsonl'; env=os.environ.copy(); env.update(QUASAR_ACO_TELEMETRY='1',QUASAR_ACO_TELEMETRY_PATH=str(out),QUASAR_ACO_TELEMETRY_MAX_BYTES='1048576')
 subprocess.run([str(exe)],env=env,check=True)
 rows=[json.loads(x) for x in out.read_text().splitlines()]
 assert len(rows)==800, len(rows)
 assert all(r['vgpr']==32 and r['sgpr']==64 and r['wave_size']==32 for r in rows)
 assert all(r['pipeline_id'] is None and r['instruction_count'] is None for r in rows)
 # Hard cap: once full, writer stops instead of exceeding the configured budget.
 capped=pathlib.Path(d)/'capped.jsonl'; env['QUASAR_ACO_TELEMETRY_PATH']=str(capped); env['QUASAR_ACO_TELEMETRY_MAX_BYTES']='4096'
 subprocess.run([str(exe)],env=env,check=True); assert capped.stat().st_size<=4096
 # CSV mode emits a header and all concurrent rows.
 env.pop('QUASAR_ACO_TELEMETRY_MAX_BYTES',None)
 csvout=pathlib.Path(d)/'telemetry.csv'; env['QUASAR_ACO_TELEMETRY_FORMAT']='csv'; env['QUASAR_ACO_TELEMETRY_PATH']=str(csvout)
 subprocess.run([str(exe)],env=env,check=True); lines=csvout.read_text().splitlines(); assert lines[0].startswith('stage_id,vgpr,sgpr,wave_size'); assert len(lines)==801, len(lines)
 # Disabled default must not create a file.
 disabled=pathlib.Path(d)/'disabled.jsonl'; env.pop('QUASAR_ACO_TELEMETRY',None); env.pop('QUASAR_ACO_TELEMETRY_FORMAT',None); env['QUASAR_ACO_TELEMETRY_PATH']=str(disabled)
 subprocess.run([str(exe)],env=env,check=True); assert not disabled.exists()
print('ACO telemetry tests: PASS (800 concurrent records, bounded output, disabled default)')
