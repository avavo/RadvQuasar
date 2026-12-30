#!/usr/bin/env python3
"""Run a read-only QAS-01 telemetry snapshot."""
import argparse,json
from .controller import run
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--profile",choices=("Balanced","Performance","Sustained","Efficiency"),default="Balanced")
    p.add_argument("--sys-root",default="/sys")
    p.add_argument("--no-android-service",action="store_true")
    p.add_argument("--output")
    a=p.parse_args()
    result=run(a.profile,a.sys_root,not a.no_android_service)
    rendered=json.dumps(result,indent=2,sort_keys=True)
    print(rendered)
    if a.output:
        with open(a.output,"w",encoding="utf-8") as f: f.write(rendered+"\\n")
if __name__=="__main__": main()
