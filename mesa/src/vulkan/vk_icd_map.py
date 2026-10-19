import argparse
from pathlib import Path
import re

p = argparse.ArgumentParser()
p.add_argument('inputs', nargs='+', type=Path)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
symbols = []
for path in a.inputs:
    for line in path.read_text(encoding='utf-8').splitlines():
        line = line.split('#', 1)[0].strip()
        if not line:
            continue
        if line.startswith('(optional) '):
            line = line[len('(optional) '):].strip()
        if not re.fullmatch(r'[A-Za-z_][A-Za-z_0-9]*', line):
            raise SystemExit('Invalid ICD symbol declaration: ' + line)
        if line in symbols:
            raise SystemExit('Duplicate ICD symbol declaration: ' + line)
        symbols.append(line)
if not symbols:
    raise SystemExit('Empty ICD export list')
a.output.write_text('{\n  global:\n' + ''.join('    ' + symbol + ';\n' for symbol in symbols) +
                    '  local:\n    *;\n};\n', encoding='utf-8', newline='\n')
