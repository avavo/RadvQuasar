"""Compare measured Vulkan advertisements with pinned upstream DXVK requirements.

No advertised feature is promoted to execution-proven by this comparison.
"""
import argparse
import hashlib
import json
import re
import subprocess
from pathlib import Path
import xml.etree.ElementTree as ET


def snapshot(path, format_names=None):
    result = {"source_sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
              "extensions": {}, "features": {}, "formats": {}, "limits": {},
              "memory": [], "heaps": [], "queues": [], "image_formats": {},
              "instance_extensions": {}, "instance_enabled": [], "properties": {}}
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        p = line.split()
        if line.startswith("DEVICE name="):
            result["name"] = line.removeprefix("DEVICE name=")
        elif p[:1] == ["API"]:
            result["api"] = [int(x) for x in p[1:]]
        elif p[:1] == ["INSTANCE_EXT"]:
            result["instance_extensions"][p[1]] = int(p[2])
        elif p[:1] == ["INSTANCE_ENABLED"]:
            result["instance_enabled"].append(p[1])
        elif p[:1] == ["PROPERTY"]:
            result["properties"][p[1]] = dict((k, int(v)) for k, v in (x.split("=") for x in p[2:]))
        elif p[:1] == ["EXT"]:
            result["extensions"][p[1]] = {"revision": int(p[2]), "status": "ADVERTISED_BUT_UNVERIFIED"}
        elif p[:1] == ["FEATURE"]:
            value = int(p[3])
            result["features"][p[1]+"."+p[2]] = {"advertised": bool(value),
                "status": "ADVERTISED_BUT_UNVERIFIED" if value else "UNSUPPORTED"}
        elif p[:1] == ["LIMIT"]:
            result["limits"][p[1]] = float(p[2]) if any(c in p[2] for c in ".e") else int(p[2])
        elif p[:1] == ["FORMAT"]:
            bits = list(map(int, p[2:]))
            result["formats"][p[1]] = dict(zip(("linear", "optimal", "buffer"), bits))
            result["formats"][p[1]].update(name=(format_names or {}).get(p[1]),
                status="ADVERTISED_BUT_UNVERIFIED" if any(bits) else "UNSUPPORTED")
        elif p[:1] == ["IMAGEFORMAT"]:
            result["image_formats"][p[1]] = {"result": int(p[2]), "sample_counts": int(p[3])}
        elif p[:1] in (["MEMORY"], ["HEAP"], ["QUEUE"]):
            name = {"MEMORY": "memory", "HEAP": "heaps", "QUEUE": "queues"}[p[0]]
            result[name].append([int(x) for x in p[1:]])
    if "api" not in result or "capability_audit=COLLECTED" not in path.read_text(encoding="utf-8", errors="replace"):
        raise ValueError(f"Incomplete capability snapshot: {path}")
    return result


def git_text(repo, tag, path):
    return subprocess.check_output(["git", "-C", str(repo), "show", f"{tag}:{path}"], text=True, encoding="utf-8")


def requirements(repo, tag, aliases, defines):
    source = git_text(repo, tag, "src/dxvk/dxvk_device_info.cpp")
    header = git_text(repo, tag, "src/dxvk/dxvk_device_info.h")
    structures = dict((b, a) for a, b in re.findall(r"(VkPhysicalDevice\w+Features\w*)\s+(\w+)\s*=", header))
    structures["core.features"] = "VkPhysicalDeviceFeatures"
    extnames = dict((a, defines[b]) for a, b in re.findall(r"VkExtensionProperties\s+(\w+)\s*=\s*vk::makeExtension\((VK_\w+_EXTENSION_NAME)", header) if b in defines)
    items = []
    pattern = r"ENABLE_(EXT_FEATURE|FEATURE|EXT)\(\s*([\w.]+)\s*,\s*(?:(\w+)\s*,\s*)?true\s*\)"
    for m in re.finditer(pattern, source):
        kind, group, field = m.groups()
        item = {"source_line": source.count("\n", 0, m.start()) + 1}
        if kind == "EXT":
            item.update(kind="extension", name=extnames[group])
        else:
            structure = structures[group]
            while structure in aliases:
                structure = aliases[structure]
            item.update(kind="feature", name=f"{structure}.{field}")
            if kind == "EXT_FEATURE":
                item["extension"] = extnames[group]
        items.append(item)
    api_header = git_text(repo, tag, "src/dxvk/dxvk_instance.h")
    major, minor = re.search(r"DxvkVulkanApiVersion\s*=\s*VK_API_VERSION_(\d)_(\d)", api_header).groups()
    sha = subprocess.check_output(["git", "-C", str(repo), "rev-parse", f"{tag}^{{commit}}"], text=True).strip()
    limits = git_text(repo, tag, "src/dxvk/dxvk_limits.h")
    push_size = int(re.search(r"MaxTotalPushDataSize\s*=\s*(\d+)", limits).group(1))
    return {"tag": tag, "commit": sha, "minimum_api": [int(major), int(minor)],
            "requirements": items, "min_push_constants": push_size,
            "source": f"https://github.com/doitsujin/dxvk/blob/{sha}/src/dxvk/dxvk_device_info.cpp"}


def check(caps, req):
    missing = []
    if caps["api"][:2] < req["minimum_api"]:
        missing.append("Vulkan " + ".".join(map(str, req["minimum_api"])))
    if caps["limits"]["maxPushConstantsSize"] < req["min_push_constants"]:
        missing.append(f'maxPushConstantsSize>={req["min_push_constants"]}')
    if not any(q[1] & 3 == 3 and q[2] for q in caps["queues"]):
        missing.append("graphics+compute queue")
    for item in req["requirements"]:
        present = (item["name"] in caps["extensions"] if item["kind"] == "extension"
                   else caps["features"].get(item["name"], {}).get("advertised", False))
        if item.get("extension") and item["extension"] not in caps["extensions"]:
            present = False
        if not present:
            missing.append(item["name"])
    return {"missing": missing, "status": "ADVERTISED_REQUIREMENTS_NOT_MET" if missing else "ADVERTISED_REQUIREMENTS_MET", "execution_proven": False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", type=Path)
    parser.add_argument("dxvk", type=Path)
    parser.add_argument("registry", type=Path)
    parser.add_argument("header", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    registry = ET.parse(args.registry).getroot()
    types = registry.findall("types/type")
    format_names = {e.get("value"): e.get("name") for e in registry.findall("enums[@name='VkFormat']/enum") if e.get("value")}
    aliases = {t.get("name"): t.get("alias") for t in types if t.get("alias")}
    defines = dict(re.findall(r'#define\s+(VK_\w+_EXTENSION_NAME)\s+"([^"]+)"', args.header.read_text(encoding="utf-8")))
    drivers = {label: snapshot(args.raw / f"caps-{label}.log", format_names) for label in ("stock", "quasar")}
    specs = [requirements(args.dxvk, tag, aliases, defines) for tag in ("v2.7.1", "v3.1.1")]
    versions = [{"source": spec, "drivers": {label: check(caps, spec) for label, caps in drivers.items()}} for spec in specs]
    tests = {}
    for cohort in ("baseline-v3", "wave64-v3"):
        tests[cohort] = {}
        exits = (args.raw / cohort / "exits.txt").read_text(encoding="utf-8")
        exit_codes = {f"{case}-{label}": int(code) for case, label, code in re.findall(r"(\S+) (\S+) exit=(\d+)", exits)}
        for path in sorted((args.raw / cohort).glob("*.log")):
            text = path.read_text(encoding="utf-8", errors="replace")
            m = re.search(r"dxvk_probe case=(\S+) status=(\S+)", text)
            code = exit_codes.get(path.stem)
            status = m.group(2) if m else "INCOMPLETE"
            if status == "PASS" and code != 0:
                status = "INCONSISTENT"
            tests[cohort][path.stem] = {"status": status, "exit_code": code,
                "result": next((l for l in text.splitlines() if l.startswith("RESULT ")), None),
                "sha256": hashlib.sha256(path.read_bytes()).hexdigest()}
    for label, caps in drivers.items():
        (args.output / f"capabilities-{label}.json").write_text(json.dumps(caps, indent=2)+"\n", encoding="utf-8")
    report = {"scope": "P7.2 native 64-bit Vulkan/DXVK audit; 32-bit and WoW64 excluded",
              "versions": versions, "tests": tests,
              "classification_note": "Advertisement is not execution. Per-feature states in capabilities-*.json are conservative; actual scoped execution results live in tests."}
    (args.output / "audit.json").write_text(json.dumps(report, indent=2)+"\n", encoding="utf-8")
    rows = ["# P7.2 — advertisement checks against pinned DXVK", "", "This is not a compatibility or CTS PASS.", "",
            "| DXVK | stock missing | Quasar missing |", "| --- | --- | --- |"]
    for version in versions:
        spec = version["source"]
        rows.append(f'| [{spec["tag"]}]({spec["source"]}) | {", ".join(version["drivers"]["stock"]["missing"]) or "none"} | {", ".join(version["drivers"]["quasar"]["missing"]) or "none"} |')
    rows += ["", "## Executed probes", "", "| Case | default stock | default Quasar | wave64 stock | wave64 Quasar |", "| --- | --- | --- | --- | --- |"]
    cases = sorted({name.rsplit("-", 1)[0] for group in tests.values() for name in group})
    for case in cases:
        fields = [tests[c].get(f"{case}-{label}", {}).get("status", "NOT TESTED") for c in ("baseline-v3", "wave64-v3") for label in ("stock", "quasar")]
        rows.append(f'| {case} | {" | ".join(fields)} |')
    (args.output / "requirements-and-probes.md").write_text("\n".join(rows)+"\n", encoding="utf-8")
    print(json.dumps({label: {"extensions": len(c["extensions"]), "feature_fields": len(c["features"]), "formats": len(c["formats"])} for label, c in drivers.items()}))


if __name__ == "__main__":
    main()
