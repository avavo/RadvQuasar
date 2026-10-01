"""Check collected 0018 native evidence; never interpret runner exit alone as PASS."""
import argparse
import hashlib
import importlib.util
import json
import re
from pathlib import Path


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read(path):
    return path.read_text(encoding="utf-8-sig", errors="strict")


def exits(path, expected):
    result = {}
    for line in read(path).splitlines():
        match = re.fullmatch(r"(.+) exit=(\d+)", line)
        require(match is not None, f"Invalid exit line: {path}: {line}")
        name, code = match.groups()
        require(name not in result, f"Duplicate exit: {path}: {name}")
        result[name] = int(code)
    require(result == expected, f"Unexpected exits: {path}: {result}")


def verify(root, baseline):
    descriptor = root / "descriptor-raw/fixed-0018-01"
    expected = {}
    for mode in ("sets", "buffer"):
        for shader in ("ssbo64", "image1", "image64", "opaque"):
            if shader == "opaque" and mode != "buffer":
                continue
            for driver in ("stock", "quasar"):
                skip = shader == "opaque" and driver == "stock"
                expected[f"{mode} {shader} {driver}"] = 3 if skip else 0
                log = read(descriptor / f"{mode}-{shader}-{driver}.log")
                if skip:
                    require("SKIP no coherent memory types=0x6a00" in log, "Wrong stock SKIP")
                    require("PHASE submit" not in log, "Stock SKIP submitted")
                    continue
                require(re.search(r"descriptor_buffer_probe=PASS .*wrong=0 guard_violations=0 gpu_tested=1", log), "Missing native verdict")
                results = re.findall(r"^RESULT offset=(\d+) wrong=0 guard_violations=0 first=0x12340007 last=0x12340046$", log, re.M)
                require(len(results) == (3 if mode == "buffer" else 1), "Missing native results")
                require(results[0] == "0", "Unexpected first heap offset")
                if mode == "buffer":
                    require(results[1] == "4096" and int(results[2]) > 4_000_000, "Missing end-of-heap case")
    exits(descriptor / "exits.txt", expected)
    old = read(baseline)
    require("opaque_descriptor_address=FAIL high32_changed=1 submit_attempted=0" in old, "Missing baseline reproducer")
    require("PHASE submit" not in old, "Unsafe baseline dispatch")
    fixed = read(descriptor / "buffer-opaque-quasar.log")
    for log, same in ((old, False), (fixed, True)):
        match = re.search(r"OPAQUE_HEAP type=2 original=(0x[0-9a-f]+) imported=(0x[0-9a-f]+)", log)
        require(match is not None, "Missing VA evidence")
        high = [int(value, 16) >> 32 for value in match.groups()]
        require((high[0] == high[1]) == same, "Unexpected high32 placement")

    regression = root / "regression-raw"
    expected = {f"{name}-{driver}": 0 for name in ("policy", "opaque", "native-dma", "ahb") for driver in ("old", "new")}
    expected["package-hal"] = 0
    expected.update({f"triangle/{i}-{driver}": 0 for i in range(1, 11) for driver in ("old", "new", "stock")})
    exits(regression / "exits.txt", expected)
    policy = [re.findall(r"^POLICY .*", read(regression / f"policy-{driver}.log"), re.M) for driver in ("old", "new")]
    require(policy[0] == policy[1] and len(policy[0]) == 8, "Memory policy changed")
    for driver in ("old", "new"):
        require(f"opaque_placed=PASS wrong=0 guard_violations=0 gpu_completed=1" in read(regression / f"opaque-{driver}.log"), "Opaque regression")
        require("native_dma_roundtrip=PASS wrong=0 guard_violations=0 gpu_completed=1" in read(regression / f"native-dma-{driver}.log"), "DMA regression")
    for name in ("ahb-old", "ahb-new", "package-hal"):
        require("RESUMEN: 14 PASS, 0 FAIL, 0 info" in read(regression / f"{name}.log"), "AHB regression")
    for i in range(1, 11):
        for driver in ("old", "new", "stock"):
            require("first_triangle=PASS wrong_pixels=0 guard_violations=0 gpu_completed=1" in read(regression / f"triangle/{i}-{driver}.log"), "Triangle regression")
    require("abi_device_matrix pass=9 unsupported=3 fail=0" in read(root / "compute-abi.log"), "ABI regression")
    require("p6_device_matrix pass=35 unsupported=2 fail=0" in read(root / "compute-p6.log"), "P6 regression")
    cases = ("xfb", "xfb_resume", "robust_buffer", "null_buffer", "robust_texel", "null_texel", "robust_image", "null_image", "descriptor_array_dynamic")
    for profile in ("baseline", "wave64"):
        expected = {}
        passed = {"robust_buffer", "null_buffer", "descriptor_array_dynamic"} if profile == "baseline" else set(cases) - {"xfb", "xfb_resume"}
        for case in cases:
            for driver in ("stock", "quasar"):
                success = driver == "stock" or case in passed
                expected[f"{case} {driver}"] = 0 if success else 1
                log = read(root / f"p72-{profile}/{case}-{driver}.log")
                require(f"dxvk_probe case={case} status={'PASS' if success else 'FAIL'}" in log, "P7.2 profile changed")
        exits(root / f"p72-{profile}/exits.txt", expected)

    spec = importlib.util.spec_from_file_location("scene_compare", Path(__file__).with_name("compare-scenes.py"))
    compare = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(compare)
    scenes, readbacks, cohorts = {}, {}, {}
    for driver in ("old", "new", "stock"):
        folder = root / f"l1/{driver}"
        logs = compare.logs(folder)
        require(len(logs) == 57, "Missing scene logs")
        counts = {state: sum(result[0] == state for result in logs.values()) for state in ("DONE", "SKIP")}
        require(counts == {"DONE": 52, "SKIP": 5}, f"Wrong scene states: {driver}: {counts}")
        exits(folder / "exits.txt", {name: 0 if state[0] == "DONE" else 3 for name, state in logs.items()})
        bins = {path.name: path for path in folder.glob("*.bin")}
        require(len(bins) == 220, "Missing readbacks")
        readbacks[driver] = bins
        scenes[driver] = counts
        cohorts[driver] = {name: hashlib.sha256(path.read_bytes()).hexdigest() for name, path in sorted(bins.items())}
    comparisons = {}
    for driver, target in (("old", 220), ("stock", 210)):
        require(readbacks[driver].keys() == readbacks["new"].keys(), "Readback names differ")
        different = []
        for name, path in readbacks[driver].items():
            match = compare.NAME.fullmatch(name)
            require(match is not None, f"Invalid readback name: {name}")
            if compare.load(path, match["fmt"]) != compare.load(readbacks["new"][name], match["fmt"]):
                different.append(name)
        require(220 - len(different) == target, f"Scene comparison changed: {driver}")
        comparisons[f"{driver}_vs_0018"] = {"exact": target, "total": 220, "different": sorted(different)}
    series = json.loads(read(root / "series-replay.json"))
    require(series["status"] == "PASS" and len(series["series"]) == 18 and len(series["files_lf_sha256"]) == 100, "Series replay incomplete")
    hashes = {str(path.relative_to(root)).replace("\\", "/"): hashlib.sha256(path.read_bytes()).hexdigest()
              for path in sorted(root.rglob("*.log")) if any(part in {"descriptor-raw", "regression-raw", "p72-baseline", "p72-wave64", "l1"} for part in path.parts) or path.name in {"compute-abi.log", "compute-p6.log"}}
    return {"status": "PASS", "scope": "native regression only; not GTA/Wrapper gameplay", "descriptor_pass": 13,
            "descriptor_skip": 1, "triangle_per_driver": 10, "ahb_per_run": 14,
            "abi": [9, 3, 0], "p6": [35, 2, 0], "p72_quasar_pass": {"baseline": 3, "wave64": 7},
            "scenes": scenes, "comparisons": comparisons, "readbacks_sha256": cohorts, "logs_sha256": hashes}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("root", type=Path)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    result = verify(args.root, args.baseline)
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print("0018_native_regression=PASS descriptor=13/1 scenes=220/220 stock=210/220 abi=9/3/0 p6=35/2/0")


if __name__ == "__main__":
    main()
