"""Compile and execute the exact route/swizzle functions from the adapted Mesa source."""
import argparse
import re
import subprocess
from pathlib import Path


def function(source, name):
    match = re.search(r'(?m)^(?:static )?(?:VkFormat|bool|VkComponentSwizzle)\s*\n' + name + r'\(', source)
    if not match:
        raise ValueError(f'Missing source function {name}')
    start = source.index('{', match.start())
    depth = 1
    end = start + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[match.start():end]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--zig', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    formats = (args.source / 'src/amd/vulkan/radv_formats.c').read_text()
    views = (args.source / 'src/amd/vulkan/radv_image_view.c').read_text()
    actual = '\n\n'.join(function(formats, n) for n in (
        'radv_bc_emulation_format', 'radv_bc_target_format', 'radv_xclipse_is_native_astc'))
    actual += '\n\n' + function(views, 'radv_bc_astc_component')
    (args.output / 'astc_policy_actual.h').write_text(actual, encoding='utf-8')
    executable = args.output.resolve() / 'astc-policy-host.exe'
    test = Path(__file__).resolve().parents[1] / 'tests/astc_policy_host.c'
    subprocess.run([str(args.zig), 'cc', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-I', str(args.source / 'include'), '-I', str(args.output.resolve()),
                    str(test), '-o', str(executable)], check=True)
    subprocess.run([str(executable)], check=True)


if __name__ == '__main__':
    main()
