"""Compare native BC1/2/3 readbacks with Samsung in an isolated Android lab."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import time

FORMATS = ("bc1rgb", "bc1", "bc2", "bc3", "bc1rgbs", "bc1s", "bc2s", "bc3s")
VARIANTS = ("tight", "padded", "tiny", "mip", "mipbatch", "multiregion", "unaligned",
            "linear", "mipfilter", "viewalias", "imagecopy", "blockcopy", "array", "volume",
            "swizzle", "gather-r", "gather-g", "gather-b", "gather-a", "gather-swizzle",
            "alpha-test", "alpha-blend", "alpha-derivative", "sample-grad", "sample-bias",
            "min", "max")
COUNTERS = ("GHG_S", "GPF_S", "GTO_S", "GCF_S", "GRH_S", "GRF_S")


def digest(data):
    return hashlib.sha256(data).hexdigest()


def inspect_result(log, pixels, name, variant, stock=False, wrapper=False):
    device = re.search(r'^device="([^"]+)" ', log, re.M)
    if stock and wrapper:
        raise ValueError('Conflicting driver identities')
    expected_driver = "Samsung Xclipse 940" if stock else "Wrapper(Quasar Xclipse 940" if wrapper else "Quasar Xclipse 940"
    if not device or not device.group(1).startswith(expected_driver):
        raise ValueError("Unexpected driver identity")
    if not re.search(r"^bcn_queries=PASS ", log, re.M):
        raise ValueError("Missing format-query contract")
    match = re.search(r"^bcn_pattern=(PASS|FAIL) format=(\S+) variant=(\S+) "
                      r"size=(\d+)x(\d+) wrong=(\d+) .*guard_violations=(\d+) .*oracle=(\S+)", log, re.M)
    if not match:
        raise ValueError("Missing complete readback result")
    status, actual_name, actual_variant, width, height, wrong, guards, oracle = match.groups()
    if (actual_name, actual_variant) != (name, variant):
        raise ValueError("Case identity mismatch")
    if int(guards):
        raise ValueError("Readback guard violation")
    if len(pixels) != int(width) * int(height) * 4:
        raise ValueError("Readback size mismatch")
    if not stock and (oracle != "stock" or status != "PASS" or int(wrong)):
        raise ValueError("Samsung reference comparison failed")
    # Only check alpha quantization when the operation preserves sampled alpha.
    # Filtering/blending and gather/swizzle change its meaning or quantization.
    plain = {"tight", "padded", "tiny", "mip", "mipbatch", "multiregion", "unaligned",
             "viewalias", "imagecopy", "blockcopy", "array", "volume", "min", "max"}
    if variant in plain:
        alpha = pixels[3::4]
        if name in {"bc1rgb", "bc1rgbs"} and any(a != 255 for a in alpha):
            raise ValueError("BC1 RGB alpha is not opaque")
        if name in {"bc1", "bc1s"} and any(a not in (0, 255) for a in alpha):
            raise ValueError("BC1 RGBA alpha is not binary")
        if name in {"bc2", "bc2s"} and any(a % 17 for a in alpha):
            raise ValueError("BC2 alpha is not a multiple of 17")
    return dict(size=[int(width), int(height)], status=status, wrong=int(wrong), oracle=oracle,
                rgba_sha256=digest(pixels))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--adb", type=Path, required=True)
    p.add_argument("--serial", required=True)
    p.add_argument("--build", type=Path, required=True)
    p.add_argument("--driver", type=Path, required=True)
    p.add_argument("--output", type=Path, required=True)
    p.add_argument("--lab", required=True, help="Fresh app-owned lab directory name")
    p.add_argument("--resume", action="store_true", help="Validate completed readbacks and resume a disconnected run")
    p.add_argument("--app", default="com.winlator.vanilla")
    p.add_argument("--formats", nargs="+", choices=FORMATS, default=FORMATS)
    p.add_argument("--variants", nargs="+", choices=VARIANTS, default=VARIANTS[:-2])
    p.add_argument("--apis", nargs="+", choices=("legacy", "core", "khr"), default=("core",))
    a = p.parse_args()
    if not re.fullmatch(r"[a-z0-9-]+", a.lab) or not re.fullmatch(r"[A-Za-z0-9_.]+", a.app):
        p.error("Invalid lab or application name")
    if a.output.exists() and not a.resume:
        p.error("Choose a fresh output directory")
    if a.resume and not (a.output / "review.json").is_file():
        p.error("Resume requires an existing review.json")
    build_manifest = json.loads((a.build / "build-manifest.json").read_text(encoding="utf-8-sig"))
    artifacts = {}
    for item in build_manifest["outputs"]:
        path = a.build / item["name"]
        data = path.read_bytes()
        if digest(data) != item["sha256"]:
            raise ValueError("Build artifact hash mismatch: " + str(path))
        artifacts[path.name] = (path, digest(data))
    artifacts["vulkan.quasar.so"] = (a.driver, digest(a.driver.read_bytes()))

    def adb(*args, timeout=45):
        return subprocess.run([str(a.adb), "-s", a.serial, *args], capture_output=True, timeout=timeout)

    def checked(*args):
        r = adb(*args)
        # Retry lost connections for reads and idempotent staging commands only.
        # GPU submissions use app_shell directly and are never blindly repeated.
        deadline = time.monotonic() + 30
        while r.returncode and (not (r.stdout + r.stderr) or
                                any(error in r.stderr for error in (b"not found", b"offline", b"error: closed"))) \
                and time.monotonic() < deadline:
            time.sleep(1)
            r = adb(*args)
        if r.returncode:
            raise RuntimeError(f"ADB exit {r.returncode}: " + (r.stdout + r.stderr).decode(errors="replace"))
        return r.stdout

    def app_shell(command, timeout=45):
        return adb("shell", "run-as " + a.app + " sh -c " + shlex.quote(command), timeout=timeout)

    def app_checked(command):
        return checked("shell", "run-as " + a.app + " sh -c " + shlex.quote(command))

    def idle():
        names = checked("shell", "ps -A -o NAME").decode(errors="replace").splitlines()
        active = [n for n in names if re.search(
            r"wineserver|GhostOfTsushima\.exe|re2\.exe|RDR2\.exe|Cuphead\.exe|gta_sa|GTA[45]\.exe|com\.faux\.vktest:run", n, re.I)]
        if active:
            raise RuntimeError("GPU workload active: " + ", ".join(active))

    def counters():
        data = checked("shell", "cat /sys/kernel/gpu/gpu_info")
        values = {}
        for key in COUNTERS:
            m = re.search(rb'"' + key.encode() + rb'":"(\d+)"', data)
            if not m:
                raise RuntimeError("Incomplete GPU counters")
            values[key] = int(m.group(1))
        return values

    def battery_temperature():
        text = checked('shell', 'dumpsys', 'battery').decode(errors='replace')
        match = re.search(r'^\s*temperature:\s*(\d+)', text, re.M)
        if not match:
            raise RuntimeError('Battery temperature unavailable')
        return int(match[1]) / 10

    idle()
    lab = "/data/user/0/" + a.app + "/files/quasar-lab/" + a.lab
    staging = "/data/local/tmp/" + a.lab
    if not a.resume:
        app_checked("test ! -e " + shlex.quote(lab) + " && mkdir -p " + shlex.quote(lab))
        checked("shell", "mkdir", "-p", staging)
        a.output.mkdir(parents=True)
    for name, (path, sha) in artifacts.items():
        if not a.resume:
            checked("push", str(path), staging + "/" + name)
            app_checked("cp " + shlex.quote(staging + "/" + name) + " " + shlex.quote(lab + "/" + name)
                        + " && chmod 700 " + shlex.quote(lab + "/" + name))
        actual = app_checked("sha256sum " + shlex.quote(lab + "/" + name)).decode().split()[0]
        if actual != sha:
            raise RuntimeError("Staged hash mismatch: " + name)
    baseline = counters()
    report = dict(result="RUNNING", serial=a.serial, lab=lab,
                  artifacts_sha256={k: v[1] for k, v in artifacts.items()},
                  formats=list(a.formats), variants=list(a.variants), apis=list(a.apis),
                  counters_before=baseline, gpu_tested=1, game_tested=0, details=[], skipped=[])
    if a.resume:
        previous = json.loads((a.output / "review.json").read_text())
        for key in ("serial", "lab", "artifacts_sha256", "formats", "variants", "apis", "counters_before"):
            if previous[key] != report[key]:
                raise ValueError("Resume configuration or GPU counters changed: " + key)
        report = previous
        report.setdefault("skipped", [])
        report.setdefault("interruptions", []).append(dict(result=report["result"], error=report.pop("error", None)))
        report["result"] = "RUNNING"

    def save():
        (a.output / "review.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    save()
    try:
        api_controls = {}
        completed = set()
        for item in report["details"]:
            key = (item["format"], item["variant"], item["api"])
            pair = []
            relative = item.get("relative", f"{key[0]}-{key[1]}/{key[2]}")
            for driver in ("stock", "quasar"):
                local = a.output / driver / relative
                pixels = (local / f"{key[0]}-{key[1]}.rgba").read_bytes()
                info = inspect_result((local / "probe.log").read_text(), pixels, key[0], key[1], driver == "stock")
                execution = json.loads((local / "execution.json").read_text())
                if info != item[driver] or execution["counters_before"] != baseline or execution["counters_after"] != baseline:
                    raise ValueError("Completed result changed: " + relative)
                pair.append(pixels)
            if pair[0] != pair[1]:
                raise ValueError("Completed readbacks differ: " + relative)
            if key[:2] in api_controls and api_controls[key[:2]] != digest(pair[0]):
                raise ValueError("Completed API readbacks differ: " + relative)
            api_controls[key[:2]] = digest(pair[0])
            completed.add(key)
        for name in a.formats:
            for variant in a.variants:
                for api in a.apis:
                    if (name, variant, api) in completed:
                        continue
                    case = f"{name}-{variant}/{api}"
                    if (a.output / "stock" / case).exists() or (a.output / "quasar" / case).exists():
                        attempt = 2
                        while (a.output / "stock" / case / f"attempt-{attempt}").exists():
                            attempt += 1
                        case += f"/attempt-{attempt}"
                    pair = []
                    infos = []
                    for driver in ("stock", "quasar"):
                        idle()
                        temperature = battery_temperature()
                        while temperature >= 42:
                            print('BATTERY_PAUSE', temperature, flush=True)
                            time.sleep(20)
                            temperature = battery_temperature()
                        idle()
                        local = a.output / driver / case
                        local.mkdir(parents=True)
                        remote = lab + "/" + driver + "/" + case
                        app_checked("mkdir -p " + shlex.quote(remote))
                        env = dict(TMPDIR=remote, MESA_SHADER_CACHE_DISABLE="true", RADV_XCLIPSE_ADPF="0",
                                   RADV_QUASAR_DIAG="0", RADV_QUASAR_QUERY_DIAG="0",
                                   LD_LIBRARY_PATH="/data/user/0/" + a.app + "/files/imagefs/usr/lib:/system/lib64",
                                   LD_PRELOAD="/system/lib64/libcrypto.so")
                        if driver == "quasar":
                            env["BCN_REFERENCE_DIR"] = lab + "/stock/" + case
                        else:
                            env['BCN_NATIVE_CAPTURE'] = '1'
                        before = counters()
                        if before != baseline:
                            raise RuntimeError("GPU counters changed outside the probe")
                        icd = "loader:/system/lib64/libvulkan.so" if driver == "stock" else lab + "/vulkan.quasar.so"
                        command = ["./vk-bcn-pattern-probe", icd, ".", name, variant, api]
                        r = app_shell("cd " + shlex.quote(lab) + " && env "
                                      + shlex.join(k + "=" + v for k, v in env.items())
                                      + " timeout -s KILL 30 " + shlex.join(command), timeout=40)
                        log = r.stdout + r.stderr
                        (local / "probe.log").write_bytes(log)
                        after = counters()
                        (local / "execution.json").write_text(json.dumps(dict(
                            command=command, environment=env, exit_code=r.returncode,
                            battery_before_c=temperature, battery_pause_c=42,
                            counters_before=before, counters_after=after), indent=2) + "\n")
                        if after != baseline:
                            raise RuntimeError("GPU counters changed; stop before running another probe")
                        if r.returncode == 3 and re.search(
                            r"^(?:SKIP samplerFilterMinmax|bcn_pattern=SKIP )", log.decode(errors="replace"), re.M):
                            report["skipped"].append(dict(format=name, variant=variant, api=api, driver=driver,
                                                          reason=log.decode(errors="replace")))
                            save()
                            print("bc123_pair=SKIP case=" + case + " driver=" + driver, flush=True)
                            break
                        if r.returncode not in ((0, 1) if driver == "stock" else (0,)):
                            raise RuntimeError(f"Unexpected probe exit {r.returncode}: {driver}/{case}")
                        remote_pixels = remote + f"/{name}-{variant}.rgba"
                        pixels = checked("exec-out", "run-as", a.app, "cat", remote_pixels)
                        (local / f"{name}-{variant}.rgba").write_bytes(pixels)
                        infos.append(inspect_result(log.decode(errors="replace"), pixels, name, variant, driver == "stock"))
                        pair.append(pixels)
                    if len(pair) != 2:
                        continue
                    if pair[0] != pair[1]:
                        raise RuntimeError("Samsung readback mismatch: " + case)
                    key = (name, variant)
                    if key in api_controls and api_controls[key] != digest(pair[0]):
                        raise RuntimeError("Upload API readback mismatch: " + case)
                    api_controls[key] = digest(pair[0])
                    report["details"].append(dict(format=name, variant=variant, api=api, relative=case, exact=True,
                                                   stock=infos[0], quasar=infos[1]))
                    save()
                    print("bc123_pair=PASS case=" + case, flush=True)
        report.update(result="INCOMPLETE" if report["skipped"] else "PASS",
                      pairs=len(report["details"]), counters_after=counters())
        save()
        print(f"bc123_review={report['result']} pairs={report['pairs']} skipped={len(report['skipped'])} game_tested=0", flush=True)
    except Exception as error:
        report.update(result="FAIL", error=str(error), pairs=len(report["details"]))
        save()
        raise


if __name__ == "__main__":
    main()
