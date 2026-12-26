#!/usr/bin/env python3
"""Analyze QUASAR XPC-04 version-1 JSONL synchronization traces (offline only)."""
import argparse, collections, json, statistics, sys

VALID = {'submit_begin', 'submit_end', 'wait_begin', 'wait_end', 'queue_idle', 'queue_busy'}

def analyze(path):
    events=[]; errors=[]
    with open(path, encoding='utf-8') as f:
        for n,line in enumerate(f,1):
            if not line.strip(): continue
            try: e=json.loads(line)
            except Exception: errors.append(f'line {n}: invalid JSON'); continue
            if e.get('schema') != 'quasar.xpc04' or e.get('version') != 1:
                errors.append(f'line {n}: unsupported schema/version'); continue
            if e.get('event') not in VALID: errors.append(f'line {n}: unknown event'); continue
            t=e.get('monotonic_ns')
            if not isinstance(t,int) or t < 0: errors.append(f'line {n}: invalid monotonic_ns'); continue
            if not all(isinstance(e.get(k),str) and e[k] for k in ('process','device','queue','sequence')):
                errors.append(f'line {n}: missing identity field'); continue
            events.append(e)
    events.sort(key=lambda x:x['monotonic_ns'])
    pending={}; durations=[]; waits=[]; seen=set()
    for e in events:
        key=(e['process'],e['device'],e['queue'],e['sequence'])
        kind=e['event']; t=e['monotonic_ns']
        if kind in ('submit_begin','wait_begin'):
            slot=(key,kind)
            if slot in pending: errors.append(f"duplicate {kind} for {key}")
            pending[slot]=t
        elif kind in ('submit_end','wait_end'):
            start_kind='submit_begin' if kind=='submit_end' else 'wait_begin'; slot=(key,start_kind)
            if slot not in pending: errors.append(f"orphan {kind} for {key}"); continue
            start=pending.pop(slot)
            if t < start: errors.append(f"negative duration for {key}"); continue
            (durations if kind=='submit_end' else waits).append(t-start)
    for (key,kind) in pending: errors.append(f'unclosed {kind} for {key}')
    def stats(a):
        if not a:return {'count':0}
        s=sorted(a); return {'count':len(s),'min_ns':s[0],'median_ns':int(statistics.median(s)),'p95_ns':s[min(len(s)-1,int(.95*(len(s)-1)))],'max_ns':s[-1]}
    return {'events':len(events),'submit_cpu':stats(durations),'wait_cpu':stats(waits),'errors':errors}

def main():
    p=argparse.ArgumentParser(); p.add_argument('trace'); a=p.parse_args(); r=analyze(a.trace)
    print(json.dumps(r,indent=2)); return 1 if r['errors'] else 0
if __name__=='__main__': sys.exit(main())
