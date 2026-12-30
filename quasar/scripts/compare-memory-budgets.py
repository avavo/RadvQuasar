#!/usr/bin/env python3
"""Compare Vulkan heap reports and BCn image requirements on an Android device."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import uuid


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--adb', default='adb')
    parser.add_argument('--serial', required=True)
    parser.add_argument('--driver', type=Path, required=True)
    parser.add_argument('--probe', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    driver, probe = args.driver.resolve(), args.probe.resolve()
    adb = [args.adb, '-s', args.serial]
    remote = '/data/local/tmp/quasar-budget-' + uuid.uuid4().hex

    def run(parts, check=True):
        return subprocess.run(adb + parts, capture_output=True, text=True, timeout=60, check=check)

    def shell(command, check=True):
        return run(['shell', command], check).stdout

    model = shell('getprop ro.product.model').strip()
    memory = {k: int(v) * 1024 for k, v in re.findall(
        r'^(MemTotal|MemAvailable):\s+(\d+) kB', shell('cat /proc/meminfo'), re.M)}
    report = {
        'model': model, 'driver_sha256': sha256(driver), 'probe_sha256': sha256(probe),
        'memory_snapshot_bytes': memory,
        'scope': 'Vulkan heap reporting and image memory requirements. No images bound or GPU work submitted.',
        'cases': [],
    }
    configs = {
        'default': {}, 'bc3': {'QUASAR_BC7_BC3': '1'},
        'exact': {'QUASAR_940_BCN_EXACT': '1'},
        'fixed_2GiB': {'RADV_XCLIPSE_HEAP_MB': '2048'},
    }
    shell('mkdir ' + remote)
    try:
        for local, name in ((driver, 'vulkan.quasar.so'), (probe, 'probe')):
            run(['push', str(local), remote + '/' + name])
            if shell('sha256sum ' + remote + '/' + name).split()[0] != sha256(local):
                raise RuntimeError('Transfer checksum mismatch')
        shell('chmod 700 ' + remote + '/probe')
        for label, options in configs.items():
            modes = ('budget',) if label == 'fixed_2GiB' else ('budget', 'allocation')
            for mode in modes:
                command = ['env', *[k + '=' + v for k, v in options.items()], 'timeout', '45',
                           remote + '/probe', remote + '/vulkan.quasar.so']
                if mode == 'budget':
                    command.append('--budget')
                output = shell(shlex.join(command))
                lines = [line for line in output.splitlines()
                         if line.startswith(('memory_budget ', 'bcn_allocation='))]
                if not lines or (mode == 'allocation' and any('PASS' not in line for line in lines)):
                    raise RuntimeError('Unexpected probe output: ' + output)
                report['cases'].append({'config': label, 'options': options, 'mode': mode, 'exit': 0, 'lines': lines})
    finally:
        shell('rm -rf ' + remote, check=False)
    args.output.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8', newline='\n')


if __name__ == '__main__':
    main()
