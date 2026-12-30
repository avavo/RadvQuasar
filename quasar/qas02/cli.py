"""QAS-02 command line: inspect SPIR-V/NIR and inspect local cache metrics."""
import argparse, json
from pathlib import Path
from .controller import ShaderIntelligenceController

def main(argv=None):
    p=argparse.ArgumentParser(prog='qas02'); p.add_argument('--cache-dir',default='.quasar-qas02-cache'); p.add_argument('--driver-version',default='unknown')
    sub=p.add_subparsers(dest='cmd',required=True)
    a=sub.add_parser('inspect'); a.add_argument('shader'); a.add_argument('--label',default='shader')
    n=sub.add_parser('inspect-nir'); n.add_argument('dump'); n.add_argument('--label',default='nir')
    r=sub.add_parser('report')
    r.add_argument('--aco-telemetry', help='existing Quasar ACO JSONL/CSV telemetry file')
    args=p.parse_args(argv); c=ShaderIntelligenceController(args.cache_dir,driver_version=args.driver_version)
    if args.cmd=='inspect': out=c.inspect(Path(args.shader).read_bytes(),args.label)
    elif args.cmd=='inspect-nir': out=c.inspect_nir(Path(args.dump).read_text(errors='replace'),args.label)
    else:
        out=c.report()
        if args.aco_telemetry: out['aco_telemetry']=c.ingest_aco_telemetry(args.aco_telemetry)
    print(json.dumps(out,indent=2,sort_keys=True)); return 0
if __name__=='__main__': raise SystemExit(main())
