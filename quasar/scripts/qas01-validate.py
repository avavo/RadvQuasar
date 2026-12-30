#!/usr/bin/env python3
"""Reproducible QAS-01 host tests and native probe builds; no Android build claim."""
from __future__ import annotations
import json, shutil, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
def run(name, command):
    p=subprocess.run(command,cwd=ROOT,text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    return {"name":name,"command":command,"returncode":p.returncode,
            "status":"PASS" if p.returncode==0 else "FAIL","output":p.stdout[-8000:]}
def main():
    results=[]
    results.append(run("QAS-01 and 0.5.1 XPC-08 integration unit tests",
        [sys.executable,"-m","unittest","quasar.qas01.tests.test_qas01",
         "quasar.tests.test_xpc08_integration"]))
    with tempfile.TemporaryDirectory(prefix="qas01-") as td:
        for compiler in ("gcc","clang"):
            path=shutil.which(compiler)
            if not path:
                results.append({"name":compiler+" native compile","status":"SKIP","reason":"compiler unavailable"})
                continue
            binary=str(Path(td)/(compiler+"-thermal-probe"))
            command=[path,"-std=c11","-Wall","-Wextra","-Werror","-O2",
                "-Iquasar/qas01/include","quasar/qas01/src/qas01_telemetry.c",
                "quasar/qas01/tools/qas01-thermal-probe.c","-o",binary]
            results.append(run(compiler+" native compile",command))
            if results[-1]["status"]=="PASS":
                fixture=Path(td)/(compiler+"/sys/class/thermal/thermal_zone0")
                fixture.mkdir(parents=True)
                (fixture/"temp").write_text("42000\n")
                (fixture/"type").write_text("gpu-thermal\n")
                results.append(run(compiler+" synthetic thermal probe",
                    [binary,str(fixture.parent)]))
    status="PASS" if all(x["status"] in ("PASS","SKIP") for x in results) else "FAIL"
    report={"schema":"quasar.qas01.validation","version":1,"status":status,
            "interpretation":"Host tests and native host compilation only; not Android ARM64/Mesa build or device validation.",
            "results":results}
    print(json.dumps(report,indent=2,sort_keys=True))
    return 0 if status=="PASS" else 1
if __name__=="__main__": raise SystemExit(main())
