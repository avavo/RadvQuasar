#!/usr/bin/env python3
"""Offline workload/queue trace analyzer for QUASAR XPC-05. No driver hooks."""
import argparse, collections, json, statistics, sys

SCHEMA='quasar.xpc05'
VALID={'job_begin','job_end','queue_idle','queue_busy'}
IDENTITY=('process','device','queue','job_id')

def _stats(values):
    if not values: return {'count':0}
    s=sorted(values)
    return {'count':len(s),'min_ns':s[0],'median_ns':int(statistics.median(s)),
            'p95_ns':s[min(len(s)-1,int(.95*(len(s)-1)))],'max_ns':s[-1],
            'total_ns':sum(s)}

def analyze(path):
    events=[]; errors=[]
    with open(path,encoding='utf-8') as f:
        for n,line in enumerate(f,1):
            if not line.strip(): continue
            try: e=json.loads(line)
            except Exception: errors.append(f'line {n}: invalid JSON'); continue
            if e.get('schema')!=SCHEMA or e.get('version')!=1:
                errors.append(f'line {n}: unsupported schema/version'); continue
            if e.get('event') not in VALID:
                errors.append(f'line {n}: unknown event'); continue
            t=e.get('monotonic_ns')
            if type(t) is not int or t<0:
                errors.append(f'line {n}: invalid monotonic_ns'); continue
            if not all(isinstance(e.get(k),str) and e[k] for k in IDENTITY):
                errors.append(f'line {n}: missing identity field'); continue
            events.append(e)
    events.sort(key=lambda x:x['monotonic_ns'])
    starts={}; durations=[]; by_queue=collections.defaultdict(list); gaps=collections.defaultdict(list)
    last_end={}; idle=collections.defaultdict(list); busy=collections.defaultdict(list)
    for e in events:
        t=e['monotonic_ns']; key=tuple(e[k] for k in IDENTITY); q=(e['process'],e['device'],e['queue']); kind=e['event']
        if kind=='job_begin':
            if key in starts: errors.append(f'duplicate job_begin for {key}')
            else: starts[key]=t
        elif kind=='job_end':
            if key not in starts: errors.append(f'orphan job_end for {key}'); continue
            start=starts.pop(key)
            if t<start: errors.append(f'negative job duration for {key}'); continue
            d=t-start; durations.append(d); by_queue[q].append(d)
            if q in last_end:
                gap=t*0 + start-last_end[q]
                if gap<0: errors.append(f'overlapping jobs on queue {q}')
                else: gaps[q].append(gap)
            last_end[q]=t
        elif kind=='queue_idle': idle[q].append(t)
        elif kind=='queue_busy': busy[q].append(t)
    for key in starts: errors.append(f'unclosed job_begin for {key}')
    queues={}
    for q,vals in by_queue.items():
        queues['/'.join(q)]={'jobs':len(vals),'job_duration':_stats(vals),'inter_job_gap':_stats(gaps[q])}
    # Idle/busy are transition timestamps only; durations require paired intervals.
    transitions={}
    for q in set(idle)|set(busy):
        transitions['/'.join(q)]={'idle_transitions':len(idle[q]),'busy_transitions':len(busy[q]),
                                  'unpaired_transitions':abs(len(idle[q])-len(busy[q]))}
    return {'schema':SCHEMA,'version':1,'events':len(events),'job_duration':_stats(durations),
            'queues':queues,'queue_transitions':transitions,
            'interpretation':'Host-observed trace intervals only; not GPU execution time, utilization, occupancy, or hardware scheduling counters.',
            'errors':errors}

def main():
    p=argparse.ArgumentParser(description=__doc__); p.add_argument('trace'); a=p.parse_args()
    r=analyze(a.trace); print(json.dumps(r,indent=2)); return 1 if r['errors'] else 0
if __name__=='__main__': sys.exit(main())
