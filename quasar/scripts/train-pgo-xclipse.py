#!/usr/bin/env python3
"""Train an instrumented Android RADV build on a supported Xclipse GPU."""

import argparse
import hashlib
import json
import re
import shlex
import subprocess
import tarfile
import tempfile
import uuid
from pathlib import Path
from pgo_profile import SCENES, convert

ROOT = Path(__file__).resolve().parents[2]
STAGES = {".vert", ".frag", ".comp", ".geom", ".tesc", ".tese", ".mesh", ".task"}


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run(args, timeout=120, check=True):
    result = subprocess.run([str(a) for a in args], capture_output=True,
                            text=True, encoding="utf-8", errors="replace", timeout=timeout)
    if check and result.returncode:
        raise RuntimeError(f"{args[0]} failed ({result.returncode}): "
                           f"{result.stdout}\n{result.stderr}")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--gpu", choices=("540", "940"), required=True)
    parser.add_argument("--build", type=Path, required=True, help="Instrumented build directory")
    parser.add_argument("--adb", type=Path, required=True)
    parser.add_argument("--serial", required=True)
    parser.add_argument("--clang", type=Path, required=True, help="Android NDK clang driver")
    parser.add_argument("--profdata", type=Path, required=True, help="Matching llvm-profdata")
    parser.add_argument("--glslang", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True, help="New host output directory")
    parser.add_argument("--rounds", type=int, choices=range(1, 6), default=2)
    args = parser.parse_args()
    manifest = json.loads((args.build / "quasar-radv-build-manifest.json").read_text(encoding="utf-8-sig"))
    profile = ROOT / "quasar/radv-integration/vendored-mesa-v058-r14/source.json"
    artifact = args.build / "src/amd/vulkan/libvulkan_radeon.so"
    if not manifest["profileGeneration"] or not manifest["thinLto"]:
        parser.error("The build must use PGO generation and ThinLTO")
    if manifest["sourceProfileSha256"].lower() != sha(profile):
        parser.error("The build does not match the current source profile")
    if manifest["artifactSha256"].lower() != sha(artifact):
        parser.error("The instrumented library does not match its build manifest")

    adb = [args.adb, "-s", args.serial]

    def shell(command, **kwargs):
        return run([*adb, "shell", command], **kwargs)

    soc = shell("getprop ro.soc.model").stdout.strip()
    model = shell("getprop ro.product.model").stdout.strip()
    expected_soc = {"540": "s5e8855", "940": "s5e9945"}[args.gpu]
    if soc.lower() != expected_soc:
        parser.error(f"Expected {expected_soc}, got {soc!r}")
    args.output.mkdir(parents=True, exist_ok=False)

    def thermal_snapshot():
        result = shell("dumpsys battery | grep -E '^  (level|temperature|AC powered|USB powered):'", check=False)
        return {"batteryStatus": result.stdout.strip(), "exitCode": result.returncode}
    thermal_before = thermal_snapshot()
    spv = args.output / "spv"
    spv.mkdir()
    for name in ("vk-scenes", "radv-icd-probe", "vk-mesh-task-probe", "vk-bcn-pattern-probe"):
        target = {"vk-scenes": "vkscenes", "vk-mesh-task-probe": "mesh-task-probe",
                  "vk-bcn-pattern-probe": "bcn-probe"}.get(name, name)
        run([args.clang, "-O2", "-DHAVE_PTHREAD", "-DHAVE_STRUCT_TIMESPEC",
             "-I" + str(ROOT / "mesa/include"),
             "-I" + str(ROOT / "mesa/include/android_stub"), "-I" + str(ROOT / "mesa/src"),
             ROOT / f"quasar/tools/{name}.c",
             "-ldl", "-lm", "-landroid", "-lmediandk", "-o", args.output / target])
    run([args.clang, "-O2", "-DHAVE_PTHREAD", "-DHAVE_STRUCT_TIMESPEC",
         "-I" + str(ROOT / "mesa/include"),
         "-I" + str(ROOT / "mesa/include/android_stub"), "-I" + str(ROOT / "mesa/src"),
         ROOT / "quasar/scripts/bench-scenes-940.c",
         "-ldl", "-lm", "-landroid", "-lmediandk", "-o", args.output / "bench-v056"])

    shader_dir = ROOT / "quasar/tests/graphics/scenes"
    shader_errors = {}
    for source in sorted(shader_dir.iterdir()):
        if source.suffix not in STAGES:
            continue
        defines = {
            "texture-gather.frag": ["-DKIND=0", "-DCOMPONENT=0", "-DDEMOTE=0", "-DOFFSET=0"],
            "bc7-astc-deferred.comp": ["-DQASTC_ROUND2", "-DQASTC_WEIGHT_DIRECT",
                                       "-DQASTC_EXTRA_PARTITIONS=2", "-DQASTC_EXTRA_SELECT"],
            "bc7-astc-single5.comp": ["-DQASTC_SINGLE5"],
        }.get(source.name, [])
        result = run([args.glslang, "-V", "--target-env", "vulkan1.2", *defines,
                      "-I" + str(shader_dir), "-I" + str(ROOT / "quasar/include"),
                      "-I" + str(ROOT / "mesa/src/compiler/glsl"), source, "-o", spv / (source.name + ".spv")],
                     check=False)
        if result.returncode:
            shader_errors[source.name] = result.stdout + result.stderr

    for name in ("compat6", "compat9"):
        run([args.glslang, "-V", "--target-env", "vulkan1.2", "-DFROM_TASK",
             shader_dir / (name + ".mesh"), "-o", spv / (name + "-task.mesh.spv")])

    remote = f"/data/local/tmp/quasar-pgo-{args.gpu}-" + uuid.uuid4().hex[:12]
    shell("mkdir " + shlex.quote(remote) + " && mkdir " + shlex.quote(remote + "/profiles"))
    for source, dest in ((artifact, "instrumented.so"), (args.output / "vkscenes", "vkscenes"),
                         (args.output / "radv-icd-probe", "radv-icd-probe"),
                         (args.output / "mesh-task-probe", "mesh-task-probe"),
                         (args.output / "bcn-probe", "bcn-probe"),
                         (args.output / "bench-v056", "bench-v056"), (spv, "spv")):
        run([*adb, "push", source, remote + "/" + dest])
    shell(f"chmod 700 {remote}/vkscenes {remote}/radv-icd-probe {remote}/mesh-task-probe {remote}/bcn-probe {remote}/bench-v056")
    probe = shell(f"cd {remote} && ./radv-icd-probe ./instrumented.so").stdout
    if not re.search(rf"Xclipse {args.gpu}", probe, re.I):
        raise RuntimeError(f"The ICD probe did not identify Xclipse {args.gpu}: " + probe)

    results = []
    for round_number in range(1, args.rounds + 1):
        for scene in SCENES:
            # Avoid competing with games. No system settings are changed.
            active = shell("ps -A | grep -Ei 'Cuphead|gta_sa|GTAIV|GTA5|RDR2' || true").stdout
            if active.strip():
                raise RuntimeError("A game is running. Close it before synthetic training.")
            command = (f"cd {remote} && LLVM_PROFILE_FILE={remote}/profiles/%m-%p.profraw "
                       "QUASAR_PGO_TRAIN=1 QUASAR_SCENE_HASH_ONLY=1 "
                       f"timeout -s KILL 45 ./vkscenes ./instrumented.so ./spv . {scene}")
            result = shell(command, timeout=60, check=False)
            log = args.output / f"{round_number}-{scene}.log"
            log.write_text(result.stdout + result.stderr, encoding="utf-8")
            status = re.search(rf"^SCENE {re.escape(scene)} status=(\w+)", result.stdout, re.M)
            status = status.group(1) if status else "CRASH_OR_TIMEOUT"
            results.append({"round": round_number, "scene": scene,
                            "status": status, "exitCode": result.returncode})
            print(f"{round_number} {scene} {status}", flush=True)
    completed = {r["scene"] for r in results if r["status"] == "DONE"}
    if len(completed) < 8:
        raise RuntimeError(f"Only {len(completed)} distinct training scenes completed")
    probes = []
    # Use short feature probes for additional compiler coverage. Stress tests
    # are deliberately outside the training workload.
    for name, command in (("mesh", "./mesh-task-probe ./instrumented.so ./spv mesh"),
                          ("task", "./mesh-task-probe ./instrumented.so ./spv task"),
                          ("bc5", "./bcn-probe ./instrumented.so ./spv bc5 tight"),
                          ("bc6u", "./bcn-probe ./instrumented.so ./spv bc6u floatview"),
                          ("bc6s", "./bcn-probe ./instrumented.so ./spv bc6s floatview"),
                          ("bc7", "./bcn-probe ./instrumented.so ./spv bc7 tight")):
        result = shell(f"cd {remote} && TMPDIR={remote} LLVM_PROFILE_FILE={remote}/profiles/%m-%p.profraw "
                       f"timeout -s KILL 60 {command}", timeout=75, check=False)
        (args.output / f"probe-{name}.log").write_text(result.stdout + result.stderr, encoding="utf-8")
        probes.append({"name": name, "exitCode": result.returncode})
        print(f"probe {name} {result.returncode}", flush=True)

    recording = []
    for workload in ("draw", "stable", "fill"):
        for frames_in_flight in (1, 3):
            name = f"record-{workload}-f{frames_in_flight}"
            command = (f"cd {remote} && LLVM_PROFILE_FILE={remote}/profiles/%m-%p.profraw "
                       f"timeout -s KILL 90 ./bench-v056 ./instrumented.so ./spv "
                       f"{workload} 120 {frames_in_flight} 0 0")
            result = shell(command, timeout=105, check=False)
            log = args.output / f"{name}.log"
            log.write_text(result.stdout + result.stderr, encoding="utf-8")
            frames = len(re.findall(r"^BENCH_FRAME ", result.stdout, re.M))
            status = "DONE" if result.returncode == 0 and frames == 120 else "FAIL"
            recording.append({"name": name, "workload": workload,
                              "framesInFlight": frames_in_flight, "frames": frames,
                              "status": status, "exitCode": result.returncode})
            print(f"{name} {status} frames={frames}", flush=True)
    if any(row["status"] != "DONE" for row in recording):
        raise RuntimeError("A command-recording training workload did not complete")
    # A single compressed transfer is much faster and more reliable over Wi-Fi
    # ADB than pulling dozens of 2 MiB profile files individually.
    remote_archive = remote + "/profiles.tar.gz"
    shell(f"tar -czf {remote_archive} -C {remote} profiles")
    local_archive = args.output / "profiles.tar.gz"
    run([*adb, "pull", remote_archive, local_archive], timeout=300)
    raw = args.output / "raw"
    raw.mkdir()
    with tarfile.open(local_archive, "r:gz") as archive:
        archive.extractall(raw, filter="data")
    profiles = sorted(raw.rglob("*.profraw"))
    if not profiles:
        raise RuntimeError("No LLVM profile counters were written")
    output = args.output / f"quasar-{args.gpu}.profdata"
    with tempfile.TemporaryDirectory(prefix="quasar-pgo-raw-") as tmp:
        indexed = Path(tmp) / "indexed.profdata"
        run([args.profdata, "merge", "-sparse", *profiles, "-o", indexed])
        renamed = convert(args.profdata, indexed, output, args.build, True)
    summary = run([args.profdata, "show", output]).stdout
    (args.output / "profdata-summary.txt").write_text(summary, encoding="utf-8")
    report = {
        "training": "Synthetic offscreen Vulkan scenes on physical hardware",
        "deviceModel": model, "soc": soc, "probe": probe, "remoteDirectory": remote,
        "sourceProfileSha256": sha(profile), "instrumentedLibrarySha256": sha(artifact),
        "profileSha256": sha(output), "profileFormat": "quasar-portable-ir-v1",
        "rebasedFunctionNames": renamed, "rawProfileCount": len(profiles),
        "rounds": args.rounds, "scenes": results, "probes": probes, "shaderCompileErrors": shader_errors,
        "shaderCompileCount": len(list(spv.glob("*.spv"))),
        "commandRecordingTraining": {"workloads": ["draw", "stable", "fill"],
                                     "framesPerRun": 120, "runs": recording,
                                     "status": "DONE"},
        "gameWorkloadTrained": False,
        "thermalSnapshots": {"before": thermal_before, "after": thermal_snapshot()},
        "thermalControlsChanged": False,
    }
    (args.output / "training.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    if re.fullmatch(r"/data/local/tmp/quasar-pgo-(540|940)-[0-9a-f]{12}", remote):
        shell(f"rm -rf {remote}", check=False)
    print(f"Profile: {output}")


if __name__ == "__main__":
    main()
