"""Summarize measured Wrapper API calls without treating overlapping waits as CPU work."""
import argparse
import collections
import json
from pathlib import Path
import statistics

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('trace', type=Path)
p.add_argument('--tail-seconds', type=float, default=30)
p.add_argument('--output', type=Path)
a = p.parse_args()
raw = a.trace.read_text().splitlines()
records = [json.loads(line) for line in raw if line.strip()]
events = [r for r in records if 'api' in r]
if not events:
    raise SystemExit('No API events recorded')
end = max(r['end_ns'] for r in events)
begin = max(min(r['start_ns'] for r in events), end - int(a.tail_seconds * 1e9))
events = [r for r in events if r['start_ns'] >= begin]

def quantile(values, fraction):
    values = sorted(values)
    return values[min(len(values) - 1, int((len(values) - 1) * fraction))]

groups = collections.defaultdict(list)
threads = collections.defaultdict(list)
for r in events:
    if r['end_ns'] < r['start_ns']:
        raise RuntimeError('Negative measured duration')
    groups[r['api']].append(r)
    threads[r['tid']].append(r)

def durations(rows):
    values = [(r['end_ns'] - r['start_ns']) / 1e6 for r in rows]
    return dict(count=len(values), total_call_ms=sum(values),
                median_ms=statistics.median(values), p95_ms=quantile(values, .95), max_ms=max(values))

result = dict(window_seconds=(end - begin) / 1e9, event_count=len(events),
              api={api: durations(rows) for api, rows in groups.items()}, presents={},
              threads={tid: {'count': len(rows), 'apis': dict(collections.Counter(r['api'] for r in rows))}
                       for tid, rows in threads.items()},
              longest_calls=sorted(events, key=lambda r:r['end_ns']-r['start_ns'], reverse=True)[:15])
presents = collections.defaultdict(list)
for row in groups.get('QueuePresentKHR', []):
    presents[row['object']].append(row)
for obj, rows in presents.items():
    rows.sort(key=lambda r:r['start_ns'])
    intervals = [(y['start_ns'] - x['start_ns']) / 1e6 for x, y in zip(rows, rows[1:])]
    if intervals:
        result['presents'][str(obj)] = dict(count=len(rows), mean_interval_ms=statistics.mean(intervals),
             median_interval_ms=statistics.median(intervals), p95_interval_ms=quantile(intervals,.95),
             measured_rate=1000/statistics.mean(intervals), tids=sorted({r['tid'] for r in rows}))
if a.output:
    a.output.write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps({k:v for k,v in result.items() if k not in {'threads','longest_calls'}}, indent=2))
