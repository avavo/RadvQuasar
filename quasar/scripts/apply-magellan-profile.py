"""Apply the pinned MAGELLAN patch series to a clean Mesa checkout."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("source", type=Path)
parser.add_argument("output", type=Path)
parser.add_argument("--manifest", type=Path, help="Archived profile manifest; defaults to profile.json")
args = parser.parse_args()
source = args.source.resolve()
profile = Path(__file__).resolve().parents[1] / "radv-integration/magellan-940"
manifest = json.loads((args.manifest or profile / "profile.json").read_text())
patch_root = profile.parent / "mesa-26.3-devel"
patches = []
if set(manifest["series"]) != set(manifest["patch_sha256"]):
    raise ValueError("Manifest must pin every patch in the series")
for name in manifest["series"]:
    patch = (patch_root / name).resolve()
    if patch.parent != profile.resolve():
        raise ValueError("MAGELLAN patches must remain in the profile directory")
    if hashlib.sha256(patch.read_bytes()).hexdigest() != manifest["patch_sha256"][name]:
        raise ValueError(f"Profile patch differs from the pinned manifest: {name}")
    patches.append(patch)
head = subprocess.check_output(["git", "-C", str(source), "rev-parse", "HEAD"], text=True).strip()
if head != manifest["base"]:
    raise ValueError("Use a checkout of the official Mesa base pinned in profile.json")
if subprocess.check_output(["git", "-C", str(source), "status", "--porcelain"], text=True).strip():
    raise ValueError("Choose a clean checkout; existing changes will not be replaced")
if args.output.exists():
    raise ValueError("Choose a new replay result path")
for patch in patches:
    subprocess.run(["git", "-c", "core.autocrlf=false", "-C", str(source), "apply", "--check", str(patch)], check=True)
    subprocess.run(["git", "-c", "core.autocrlf=false", "-C", str(source), "apply", str(patch)], check=True)
spec = importlib.util.spec_from_file_location("mesa_replay", Path(__file__).with_name("verify-mesa-series.py"))
replay = importlib.util.module_from_spec(spec)
spec.loader.exec_module(replay)
replay.SERIES = manifest["series"]
result = replay.verify(source)
if result["files_lf_sha256"] != manifest["files_lf_sha256"]:
    raise ValueError("Applied source does not match the active profile manifest")
args.output.parent.mkdir(parents=True, exist_ok=True)
args.output.write_text(json.dumps(result, indent=2) + "\n", newline="\n")
print(f"magellan_profile=PASS files={len(result['files_lf_sha256'])}")
