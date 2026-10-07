"""Check a capability audit for an exact extension-only change, without GPU work."""
import argparse
import hashlib
import json
from pathlib import Path


STABLE_PREFIXES = (
    'API ', 'DEVICE ', 'IDENTITY ', 'INSTANCE_EXT ', 'INSTANCE_ENABLED ',
    'FEATURE ', 'LIMIT ', 'QUEUE ', 'HEAP ', 'MEMORY ', 'FORMAT ', 'IMAGEFORMAT ', 'PROPERTY ',
)


def parse(text):
    extensions = {}
    stable = set()
    instance_extensions = set()
    collected = False
    for line in text.splitlines():
        line = line.strip()
        if line.startswith('FAIL ') or 'capability_audit=FAIL' in line:
            raise ValueError('Capability audit failed')
        if line == 'capability_audit=COLLECTED execution_proven=0':
            collected = True
        if line.startswith('EXT '):
            fields = line.split()
            if len(fields) != 3 or not fields[1].startswith('VK_'):
                raise ValueError('Malformed extension record')
            if fields[1] in extensions:
                raise ValueError('Duplicate device extension')
            version = int(fields[2])
            if version <= 0:
                raise ValueError('Invalid spec version')
            extensions[fields[1]] = version
        if line.startswith(STABLE_PREFIXES):
            stable.add(line)
        if line.startswith('INSTANCE_EXT '):
            instance_extensions.add(line)
    if not collected or not extensions or not any(line.startswith('API ') for line in stable):
        raise ValueError('Incomplete capability audit')
    return extensions, stable, instance_extensions


def compare(before_text, after_text, expected_additions, expected_field_additions=()):
    before, before_stable, before_instance = parse(before_text)
    after, after_stable, after_instance = parse(after_text)
    removed = sorted(before.keys() - after.keys())
    added = sorted(after.keys() - before.keys())
    changed_versions = sorted(name for name in before.keys() & after.keys() if before[name] != after[name])
    if removed or changed_versions or added != sorted(expected_additions):
        raise ValueError(f'Unexpected extension delta: added={added}, removed={removed}, versions={changed_versions}')
    expected_fields = set(expected_field_additions)
    if before_stable & expected_fields or after_stable - before_stable != expected_fields or before_stable - after_stable:
        raise ValueError('Non-extension capability fields changed')
    return {
        'status': 'PASS', 'before_device_extensions': len(before), 'after_device_extensions': len(after),
        'before_instance_extensions': len(before_instance), 'after_instance_extensions': len(after_instance),
        'added': {name: after[name] for name in added}, 'removed': removed,
        'changed_versions': changed_versions, 'unchanged_capability_records': len(before_stable),
        'added_capability_records': sorted(expected_fields),
        'execution_proven': False,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path)
    parser.add_argument('after', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--expect-add', action='append', required=True)
    parser.add_argument('--expect-field-add', action='append', default=[])
    args = parser.parse_args()
    if args.output.resolve() in (args.before.resolve(), args.after.resolve()):
        parser.error('Output must not overwrite input')
    result = compare(args.before.read_text(encoding='utf-8-sig'),
                     args.after.read_text(encoding='utf-8-sig'), args.expect_add, args.expect_field_add)
    result['input_sha256'] = {
        name: hashlib.sha256(path.read_bytes()).hexdigest()
        for name, path in (('before', args.before), ('after', args.after))
    }
    args.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    print(f"extension_delta=PASS device={result['before_device_extensions']}->{result['after_device_extensions']} gpu_submits=0")


if __name__ == '__main__':
    main()
