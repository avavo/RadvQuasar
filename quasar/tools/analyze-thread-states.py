"""Summarize winlator-thread-state-sampler output: per-thread CPU, run-queue delay and wait reasons,
plus an ASCII timeline of the busiest threads.

Usage: analyze-thread-states.py <samples.txt> [--timeline-ms 600] [--top 18]
"""
import argparse
import collections

SYSCALLS = {98: 'futex', 73: 'ppoll', 22: 'epoll_pwait', 63: 'read', 64: 'write', 101: 'nanosleep',
            115: 'clock_nanosleep', 29: 'ioctl', 67: 'pread64', 17: 'getcwd', 124: 'sched_yield',
            72: 'pselect6', 207: 'recvfrom', 212: 'recvmsg', 211: 'sendmsg', 57: 'close', 56: 'openat',
            -1: 'running', -2: '?'}

p = argparse.ArgumentParser()
p.add_argument('samples')
p.add_argument('--timeline-ms', type=float, default=600.0)
p.add_argument('--timeline-start-ms', type=float, default=None)
p.add_argument('--top', type=int, default=18)
a = p.parse_args()

rows = collections.defaultdict(list)
comm = {}
for line in open(a.samples, encoding='utf-8', errors='replace'):
    if line.startswith('#'):
        continue
    f = line.split()
    if len(f) < 11:
        continue
    t, tid, state, cpu, run_ns, delay_ns, wchan, nr, a0, a2 = f[:10]
    name = ' '.join(f[10:])
    rows[int(tid)].append((int(t), state, int(cpu), int(run_ns), int(delay_ns), wchan, int(nr), a0, a2))
    comm[int(tid)] = name

t0 = min(r[0][0] for r in rows.values())
t1 = max(r[-1][0] for r in rows.values())
wall = (t1 - t0) / 1e9
print('threads %d, window %.2f s' % (len(rows), wall))
stats = []
for tid, r in rows.items():
    if len(r) < 2:
        continue
    span = (r[-1][0] - r[0][0]) / 1e9 or 1e-9
    run = (r[-1][3] - r[0][3]) / 1e9
    delay = (r[-1][4] - r[0][4]) / 1e9
    rfrac = sum(1 for x in r if x[1] == 'R') / len(r)
    waits = collections.Counter()
    for x in r:
        if x[1] != 'R':
            waits['%s/%s%s' % (x[1], SYSCALLS.get(x[6], str(x[6])), '' if x[5] == '-' else ':' + x[5])] += 1
    cpus = collections.Counter(x[2] for x in r if x[1] == 'R')
    stats.append((run / span, delay / span, rfrac, tid, waits, cpus))

stats.sort(reverse=True)
print('%7s %6s %6s %5s  %-22s %-28s %s' % ('tid', 'cpu%', 'rq%', 'R%', 'comm', 'cpus(R)', 'top waits'))
for run, delay, rfrac, tid, waits, cpus in stats[:40]:
    w = ', '.join('%s %d%%' % (k, 100 * v / max(1, sum(waits.values()))) for k, v in waits.most_common(2))
    c = ' '.join('%d:%d' % kv for kv in sorted(cpus.items()))
    print('%7d %5.1f%% %5.1f%% %4.0f%%  %-22.22s %-28.28s %s' % (tid, 100 * run, 100 * delay, 100 * rfrac,
                                                              comm[tid], c, w))
tot_run = sum(s[0] for s in stats)
tot_delay = sum(s[1] for s in stats)
print('process total: %.2f cores running, %.2f cores waiting in run queue' % (tot_run, tot_delay))

# Timeline: one column per sample, 'R' running/runnable, '.' sleeping, 'D' uninterruptible.
top = [s[3] for s in stats[:a.top]]
times = sorted({x[0] for x in rows[top[0]]})
start = t0 + int((a.timeline_start_ms if a.timeline_start_ms is not None else wall * 500) * 1e6)
cols = [t for t in times if start <= t <= start + a.timeline_ms * 1e6]
print('\ntimeline from +%.0f ms, %d samples (each column one sample)' % ((start - t0) / 1e6, len(cols)))
for tid in top:
    m = {x[0]: x for x in rows[tid]}
    line = ''
    for t in cols:
        x = m.get(t)
        if not x:
            line += ' '
        elif x[1] == 'R':
            line += 'R' if x[2] >= 4 else 'r'  # lowercase = little core
        elif x[1] == 'D':
            line += 'D'
        else:
            line += '.'
    print('%7d %-16.16s %s' % (tid, comm[tid], line))
