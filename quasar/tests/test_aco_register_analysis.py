#!/usr/bin/env python3
import importlib.util
import json
import pathlib
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "quasar/scripts/analyze-aco-registers.py"
spec = importlib.util.spec_from_file_location("register_analysis", SCRIPT)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


def main():
    rows = [
        {"stage_id": 4, "vgpr": 32, "sgpr": 48, "wave_size": 32, "code_bytes": 128,
         "spilled_vgpr": 0, "spilled_sgpr": 0, "shader_hash": "aa"},
        {"stage_id": 4, "vgpr": 64, "sgpr": 64, "wave_size": 64, "code_bytes": 256,
         "spilled_vgpr": 4, "spilled_sgpr": 0, "shader_hash": "bb"},
        {"stage_id": 5, "vgpr": 48, "sgpr": 32, "wave_size": 32, "code_bytes": 192,
         "spilled_vgpr": 0, "spilled_sgpr": 2, "shader_hash": "cc"},
    ]
    result = module.summarize(rows)
    assert result["record_count"] == 3
    assert result["overall"]["spill"]["records_with_spills"] == 2
    assert result["by_stage_id"]["4"]["shader_records"] == 2
    assert result["highest_register_pressure_observations"][0]["shader_hash"] == "bb"
    assert result["occupancy"]["status"] == "not_computed"

    with tempfile.TemporaryDirectory() as tmp:
        path = pathlib.Path(tmp) / "telemetry.jsonl"
        path.write_text("\n".join(json.dumps(row) for row in rows) + "\n", encoding="utf-8")
        loaded = module.load_rows(path)
        assert len(loaded) == 3
        csv_path = pathlib.Path(tmp) / "telemetry.csv"
        csv_path.write_text(
            "stage_id,vgpr,sgpr,wave_size,code_bytes,spilled_vgpr,spilled_sgpr,shader_hash_fnv1a64\n"
            "4,32,48,32,128,0,0,aa\n", encoding="utf-8")
        assert len(module.load_rows(csv_path)) == 1

    print("XPC-02 register analysis tests: PASS")


if __name__ == "__main__":
    main()
