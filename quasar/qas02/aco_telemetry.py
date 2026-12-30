"""Ingest Quasar's existing RADV/ACO binary-callback telemetry records."""
from __future__ import annotations
import csv, json
from pathlib import Path


def load_records(path: str) -> list[dict]:
    p=Path(path)
    if p.suffix.lower()=='.csv':
        with p.open(newline='',encoding='utf-8') as f:
            return [dict(r) for r in csv.DictReader(f)]
    records=[]
    with p.open(encoding='utf-8') as f:
        for line_no,line in enumerate(f,1):
            if not line.strip(): continue
            try: obj=json.loads(line)
            except json.JSONDecodeError as exc: raise ValueError(f"invalid JSONL at line {line_no}: {exc}") from exc
            if not isinstance(obj,dict): raise ValueError(f"record at line {line_no} is not an object")
            records.append(obj)
    return records


def summarize(records: list[dict]) -> dict:
    intervals=[]; code_bytes=0; vgpr_spills=0; sgpr_spills=0; stages={}; hashes=set(); invalid=0
    for r in records:
        try:
            ns=int(r['elapsed_until_binary_callback_ns']); size=int(r.get('code_bytes',0))
            if ns < 0 or size < 0: raise ValueError('negative metric')
            intervals.append(ns); code_bytes+=size
            vgpr_spills+=int(r.get('spilled_vgpr',0)); sgpr_spills+=int(r.get('spilled_sgpr',0))
            stage=str(r.get('stage_id','unknown')); stages[stage]=stages.get(stage,0)+1
            h=r.get('shader_hash_fnv1a64')
            if h: hashes.add(str(h))
        except (KeyError,TypeError,ValueError): invalid+=1
    n=len(intervals)
    return {"schema":"quasar.qas02.aco-telemetry-summary","version":1,
            "records_seen":len(records),"records_valid":n,"records_invalid":invalid,
            "reported_callback_interval_mean_ms":(sum(intervals)/n/1e6 if n else None),
            "reported_callback_interval_max_ms":(max(intervals)/1e6 if n else None),
            "reported_code_bytes_total":code_bytes,"vgpr_spill_total":vgpr_spills,
            "sgpr_spill_total":sgpr_spills,"unique_shader_hashes":len(hashes),
            "stage_counts":stages,
            "interpretation":"Existing RADV/ACO begin-to-binary-callback interval; not a separately instrumented wall-clock GPU execution time. Cache hit/miss and pipeline identifiers are unavailable in this record schema."}
