"""Compare named Vulkan device extensions from probe output or Winlator logs."""

import argparse
import json
from pathlib import Path
import re

PROBE = re.compile(r"^extension=(VK_[A-Za-z0-9_]+):(\d+)$")
AUDIT = re.compile(r"^EXT\s+(VK_[A-Za-z0-9_]+)\s+(\d+)$")
WINLATOR = re.compile(
    r"Available Vulkan device extension:\s*(VK_[A-Za-z0-9_]+)\s*\(specVersion=(\d+)\)"
)
THREAD = re.compile(r"^\S+\s+\S+\s+(\d+)\s+(\d+)\s+")


def snapshots(text):
    """Return distinct enumerations without merging separate application runs."""
    groups = {}
    kind = None
    for line in text.splitlines():
        line = line.strip()
        match = PROBE.match(line) or AUDIT.match(line)
        if match:
            current_kind, key = "probe", "probe"
        else:
            match = WINLATOR.search(line)
            if not match:
                continue
            thread = THREAD.match(line)
            current_kind = "winlator"
            key = thread.groups() if thread else "unknown"
        if kind and kind != current_kind:
            raise ValueError("Mixed probe and Winlator records in one file")
        kind = current_kind
        name, version = match.groups()
        version = int(version)
        if version < 1:
            raise ValueError("Invalid extension version")
        records = groups.setdefault(key, [])
        if not records or name in records[-1]:
            records.append({})
        records[-1][name] = version
    result = []
    for records in groups.values():
        for record in records:
            if record not in result:
                result.append(record)
    if not result:
        raise ValueError("No named device extensions found")
    return result


def select(text, index=None):
    records = snapshots(text)
    if index is None:
        if len(records) != 1:
            raise ValueError(f"Found {len(records)} distinct snapshots; select one by number")
        return records[0]
    if index < 1 or index > len(records):
        raise ValueError(f"Snapshot must be between 1 and {len(records)}")
    return records[index - 1]


def compare(old, new):
    return {
        "old_count": len(old),
        "new_count": len(new),
        "removed": {name: old[name] for name in sorted(old.keys() - new.keys())},
        "added": {name: new[name] for name in sorted(new.keys() - old.keys())},
        "version_changes": {
            name: {"old": old[name], "new": new[name]}
            for name in sorted(old.keys() & new.keys()) if old[name] != new[name]
        },
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("old", type=Path)
    parser.add_argument("new", type=Path)
    parser.add_argument("--old-snapshot", type=int)
    parser.add_argument("--new-snapshot", type=int)
    args = parser.parse_args()
    try:
        old = select(args.old.read_text(encoding="utf-8-sig", errors="replace"), args.old_snapshot)
        new = select(args.new.read_text(encoding="utf-8-sig", errors="replace"), args.new_snapshot)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(json.dumps(compare(old, new), indent=2))


if __name__ == "__main__":
    main()
