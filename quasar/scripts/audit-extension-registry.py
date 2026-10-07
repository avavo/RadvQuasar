"""Map measured ICD/Wrapper advertisements to a pinned Vulkan registry, without writes to a driver."""
import argparse
import hashlib
import json
from pathlib import Path
import xml.etree.ElementTree as ET

from importlib.util import module_from_spec, spec_from_file_location

_spec = spec_from_file_location('extension_delta', Path(__file__).with_name('compare-extension-audit.py'))
_delta = module_from_spec(_spec)
_spec.loader.exec_module(_delta)


def inventory(registry_bytes, direct_text, wrapper_text):
    direct, _, _ = _delta.parse(direct_text)
    wrapper, _, _ = _delta.parse(wrapper_text)
    tree = ET.fromstring(registry_bytes)
    extensions = tree.find('extensions')
    if extensions is None:
        raise ValueError('Registry has no extensions')
    records = {}
    for extension in extensions:
        private_android = extension.get('name') == 'VK_ANDROID_native_buffer'
        if extension.get('type') != 'device' or ('vulkan' not in extension.get('supported', '').split(',') and not private_android):
            continue
        name = extension.get('name')
        if not name or name in records:
            raise ValueError('Missing or duplicate registry extension')
        commands, features, types = set(), set(), set()
        requirements = []
        for require in extension.findall('require'):
            if require.get('api') and 'vulkan' not in require.get('api').split(','):
                continue
            commands.update(item.get('name') for item in require.findall('command'))
            features.update((item.get('struct'), item.get('name')) for item in require.findall('feature'))
            types.update(item.get('name') for item in require.findall('type'))
            if require.get('depends'):
                requirements.append(require.get('depends'))
        records[name] = {
            'direct_advertised': name in direct,
            'wrapper_advertised': name in wrapper,
            'registry_depends': extension.get('depends'),
            'conditional_requirements': sorted(set(requirements)),
            'promoted_to': extension.get('promotedto'),
            'private_loader_interface': private_android,
            'commands': sorted(commands),
            'features': [{'struct': struct, 'name': field} for struct, field in sorted(features)],
            'types': sorted(types),
            'execution_proven': False,
        }
    unknown = sorted((direct.keys() | wrapper.keys()) - records.keys())
    if unknown:
        raise ValueError(f'Measured names absent from Vulkan device registry: {unknown}')
    return {
        'status': 'INVENTORIED_NOT_EXECUTION_PROOF',
        'registry_sha256': hashlib.sha256(registry_bytes).hexdigest(),
        'direct_device_count': len(direct), 'wrapper_device_count': len(wrapper),
        'registry_device_count': len(records),
        'direct_not_wrapper': sorted(direct.keys() - wrapper.keys()),
        'wrapper_not_direct': sorted(wrapper.keys() - direct.keys()),
        'not_advertised_direct': sorted(records.keys() - direct.keys()),
        'extensions': dict(sorted(records.items())),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('registry', type=Path)
    parser.add_argument('direct', type=Path)
    parser.add_argument('wrapper', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    if args.output.exists() or args.output.resolve() in {p.resolve() for p in (args.registry, args.direct, args.wrapper)}:
        parser.error('Refusing to overwrite output or inputs')
    result = inventory(args.registry.read_bytes(), args.direct.read_text(encoding='utf-8-sig'),
                       args.wrapper.read_text(encoding='utf-8-sig'))
    result['input_sha256'] = {name: hashlib.sha256(path.read_bytes()).hexdigest()
                             for name, path in (('direct', args.direct), ('wrapper', args.wrapper))}
    args.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    print(f"extension_inventory=COLLECTED registry={result['registry_device_count']} "
          f"direct={result['direct_device_count']} wrapper={result['wrapper_device_count']} gpu_submits=0")


if __name__ == '__main__':
    main()
