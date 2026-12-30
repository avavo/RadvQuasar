"""Bounded compile-task scheduler with QAS-01 thermal-aware admission policy."""
from __future__ import annotations
from dataclasses import dataclass, field
import heapq, itertools, threading, time

@dataclass(order=True)
class CompileTask:
    sort_key: tuple
    shader_key: str=field(compare=False)
    priority: int=field(compare=False,default=0)
    submitted_at: float=field(compare=False,default_factory=time.monotonic)
    payload: object=field(compare=False,default=None)

class CompilationScheduler:
    def __init__(self, max_workers: int=2, max_pending: int=128, thermal_limit_c: float=80.0):
        self.max_workers=max(1,int(max_workers)); self.max_pending=max(1,int(max_pending)); self.thermal_limit_c=float(thermal_limit_c)
        self._queue=[]; self._seq=itertools.count(); self._lock=threading.Lock(); self._active=0; self._completed=0; self._rejected=0
    def thermal_policy(self, qas01_snapshot: dict|None) -> dict:
        temps=[z.get('temperature_c') for z in (qas01_snapshot or {}).get('thermal_zones',[]) if isinstance(z.get('temperature_c'),(int,float))]
        peak=max(temps) if temps else None
        if peak is None: return {"workers":self.max_workers,"state":"unknown","peak_temperature_c":None,"reason":"No QAS-01 thermal readings; conservative configured concurrency retained."}
        if peak >= self.thermal_limit_c: workers=1; state="hot"
        elif peak >= self.thermal_limit_c-10: workers=max(1,(self.max_workers+1)//2); state="warm"
        else: workers=self.max_workers; state="normal"
        return {"workers":workers,"state":state,"peak_temperature_c":peak,"reason":"Admission policy only; does not alter device clocks or thermal controls."}
    def submit(self, shader_key: str, payload=None, priority: int=0) -> bool:
        with self._lock:
            if len(self._queue)>=self.max_pending: self._rejected+=1; return False
            seq=next(self._seq); heapq.heappush(self._queue,CompileTask((-int(priority),seq),shader_key,int(priority),payload=payload)); return True
    def take(self, thermal_snapshot: dict|None=None) -> CompileTask|None:
        policy=self.thermal_policy(thermal_snapshot)
        with self._lock:
            if self._active>=policy['workers'] or not self._queue: return None
            self._active+=1; return heapq.heappop(self._queue)
    def complete(self) -> None:
        with self._lock:
            if self._active<=0: raise RuntimeError('no active compilation task')
            self._active-=1; self._completed+=1
    def stats(self) -> dict:
        with self._lock: return {"pending":len(self._queue),"active":self._active,"completed":self._completed,"rejected":self._rejected,"configured_workers":self.max_workers}
