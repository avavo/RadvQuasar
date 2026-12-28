"""Verify the Xclipse 940 live memory-budget option defaults and overrides."""
import argparse
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cc', default='cc')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix='quasar-memory-budget-') as temp:
        executable = Path(temp) / 'memory-budget-default'
        subprocess.run([
            *shlex.split(args.cc), '-std=c11', '-Wall', '-Wextra', '-Werror',
            '-pthread', '-I', str(ROOT / 'quasar/include'),
            str(ROOT / 'quasar/tests/memory-budget-default-host.c'),
            str(ROOT / 'quasar/src/quasar_options.c'), '-o', str(executable),
        ], check=True, cwd=ROOT)
        cases = [('unset', None, 0), ('disabled', '0', 1), ('enabled', '1', 0)]
        for label, option, expected in cases:
            env = os.environ.copy()
            if option is None:
                env.pop('QUASAR_MEMORY_LIMITS', None)
            else:
                env['QUASAR_MEMORY_LIMITS'] = option
            result = subprocess.run([str(executable)], env=env, check=False, cwd=ROOT)
            if result.returncode != expected:
                raise SystemExit(f'{label} memory budget option failed with {result.returncode}')
    print('PASS xclipse940_memory_policy default=enabled explicit_disable=disabled explicit_enable=enabled')


if __name__ == '__main__':
    main()
