"""Compare Quasar's host BC7 decoders against Mesa's BPTC decoder."""
import argparse
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--zig', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    executable = output / 'bc7-mesa-reference.exe'
    defines = ('HAVE___BUILTIN_FFS', 'HAVE___BUILTIN_FFSLL', 'HAVE___BUILTIN_CLZ',
               'HAVE___BUILTIN_CLZLL', 'HAVE___BUILTIN_CTZ', 'HAVE___BUILTIN_UNREACHABLE',
               'HAVE_STRUCT_TIMESPEC')
    subprocess.run([str(args.zig), 'c++', '-std=c++17', '-O2', '-D_GNU_SOURCE',
                    *['-D' + define for define in defines],
                    *['-I' + str(root / path) for path in ('mesa/src', 'mesa/include', 'quasar/include')],
                    str(root / 'quasar/tests/bc7-mesa-reference.cpp'), '-o', str(executable)], check=True)
    subprocess.run([str(executable)], check=True)


if __name__ == '__main__':
    main()
