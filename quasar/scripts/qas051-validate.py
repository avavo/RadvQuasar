#!/usr/bin/env python3
"""Host-side validation for QUASAR QAS 0.5.1; no device-build claim."""
from __future__ import annotations
import json, subprocess, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
def run(name, cmd):
    p = subprocess.run(cmd, cwd=ROOT, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    return {"name":name,"command":cmd,"returncode":p.returncode,
            "status":"PASS" if p.returncode == 0 else "FAIL","output":p.stdout[-10000:]}
def main():
    py=sys.executable
    results=[
      run("QAS-01 + XPC-08 + QAS-02 unit tests",[py,"-m","unittest",
          "quasar.qas01.tests.test_qas01","quasar.tests.test_xpc08_integration",
          "quasar.qas02.tests.test_qas02","-v"]),
      run("QAS-01 native GCC/Clang probes and synthetic thermal fixtures",
          [py,"quasar/scripts/qas01-validate.py"]),
      run("QAS Python bytecode compilation",[py,"-m","compileall","-q","quasar/qas01","quasar/qas02"]),
      run("Existing RADV/ACO telemetry stress test",[py,"quasar/scripts/test-aco-telemetry.py"])
    ]
    status="PASS" if all(x["status"]=="PASS" for x in results) else "FAIL"
    print(json.dumps({"schema":"quasar.qas051.validation","version":1,"status":status,
      "scope":"Host tests only; not Android ARM64 build, Vulkan CTS or physical Exynos/Xclipse validation.",
      "results":results},indent=2,sort_keys=True))
    return 0 if status=="PASS" else 1
if __name__=="__main__": raise SystemExit(main())
