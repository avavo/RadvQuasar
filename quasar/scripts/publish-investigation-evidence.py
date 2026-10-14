"""Create separate public JSON derivatives; preserve raw records and hashes."""
import argparse
import hashlib
import json
from pathlib import Path
import re

COUNTERS=('GHG_S','GPF_S','GTO_S','GCF_S','GRH_S','GRF_S')
IDENTIFIER_KEYS={'serial','device_serial','android_id'}

def identifiers(value):
    result=set()
    if isinstance(value,dict):
        for key,item in value.items():
            if key.lower() in IDENTIFIER_KEYS and isinstance(item,str) and item:
                result.add(item)
            result.update(identifiers(item))
    elif isinstance(value,list):
        for item in value: result.update(identifiers(item))
    return result

def sanitize(value,redacted,key=''):
    if key.lower() in IDENTIFIER_KEYS: return '[REDACTED_DEVICE_IDENTIFIER]'
    if isinstance(value,dict): return {k:sanitize(v,redacted,k) for k,v in value.items()}
    if isinstance(value,list): return [sanitize(v,redacted) for v in value]
    if isinstance(value,str):
        if key in {'counters_before','counters_after','counters'}:
            counters={name:int(match.group(1)) for name in COUNTERS
                      if (match:=re.search('"'+name+'":"(\\d+)"',value))}
            if counters: return counters
        for identifier in redacted: value=value.replace(identifier,'[DEVICE_SERIAL]')
    return value

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('sessions',type=Path,nargs='+')
    parser.add_argument('--redact-device-identifier',action='append',default=[])
    parser.add_argument('--synthetic-logs',action='store_true',
                        help='Include only logs already reviewed as synthetic probes; do not use for game captures')
    args=parser.parse_args()
    digest=lambda blob:hashlib.sha256(blob).hexdigest()
    for session in args.sessions:
        session=session.resolve();public=session/'public';public.mkdir(exist_ok=True)
        parsed=[];redacted=set(args.redact_device_identifier)
        for original in sorted(session.glob('*.json')):
            if original.stat().st_size>=500000:continue
            raw=original.read_bytes();data=json.loads(raw.decode('utf-8-sig'))
            redacted.update(identifiers(data));parsed.append((original,raw,data))
        entries=[]
        for original,raw,data in parsed:
            clean=sanitize(data,redacted)
            if not isinstance(clean,dict): clean={'reported_data':clean}
            clean['_publication']={'original_sha256':digest(raw),'original_local_name':original.name,
                'derivative':True,'sanitization':['Device serial/Android ID redacted when present',
                    'GPU info strings reduced to six fault counters when present'],
                'hashes_in_report':'Hashes refer to original laboratory artifacts, unless marked as derivative hashes'}
            blob=(json.dumps(clean,indent=2,ensure_ascii=False)+'\n').encode('utf-8')
            (public/original.name).write_bytes(blob)
            entries.append({'path':original.name,'original_sha256':digest(raw),'derivative_sha256':digest(blob)})
        if args.synthetic_logs:
            for original in sorted(session.glob('*.log')):
                raw=original.read_bytes();clean=sanitize(raw.decode('utf-8'),redacted).encode('utf-8')
                (public/original.name).write_bytes(clean)
                entries.append({'path':original.name,'original_sha256':digest(raw),
                                'derivative_sha256':digest(clean),'synthetic_probe_log':True})
        report={'policy':'Separate sanitized derivatives; raw laboratory artifacts remain local',
                'session':session.name,'entries':entries}
        (public/'publication.json').write_bytes((json.dumps(report,indent=2)+'\n').encode('utf-8'))
        print(f'public_evidence=PASS session={session.name} files={len(entries)}')

if __name__=='__main__':main()
