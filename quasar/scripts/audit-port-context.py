"""Compare changed Mesa context with a pinned reference delta, without inferring authorship."""
import argparse
import difflib
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tarfile

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--profile', type=Path, required=True)
p.add_argument('--archive', type=Path, required=True)
p.add_argument('--reference', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
profile = json.loads(a.profile.read_bytes())
sha = lambda data: hashlib.sha256(data).hexdigest()
if sha(a.archive.read_bytes()) != profile['upstream_archive_sha256']:
    raise RuntimeError('Official source archive identity differs')
reference = subprocess.check_output(['git', '-C', str(a.reference), 'rev-parse', 'HEAD'], text=True).strip()
if reference != 'e4b202ed06e1cf0170d436e01b0ff633036de7d6':
    raise RuntimeError('Reference tree is not the audited revision')
names = profile['changed_or_added_mesa_files']
base = {}
with tarfile.open(a.archive, 'r|gz') as archive:
    for member in archive:
        name = '/'.join(member.name.split('/')[1:])
        if name in names and member.isfile():
            base[name] = archive.extractfile(member).read()

def lines(data):
    return data.decode('utf-8', errors='replace').replace('\r\n', '\n').splitlines()

def changed(before, after):
    result = set()
    for tag, _, _, begin, end in difflib.SequenceMatcher(None, before, after, autojunk=False).get_opcodes():
        if tag in ['replace', 'insert']:
            result.update(range(begin, end))
    return result

rows = []
for name in names:
    current, reference_file = root / 'mesa' / name, a.reference / name
    if not current.is_file() or not reference_file.is_file() or b'\0' in current.read_bytes():
        continue
    upstream = lines(base.get(name, b''))
    left, right = lines(reference_file.read_bytes()), lines(current.read_bytes())
    left_delta, right_delta = changed(upstream, left), changed(upstream, right)
    matches = []
    for block in difflib.SequenceMatcher(None, left, right, autojunk=False).get_matching_blocks():
        context = right[block.b:block.b + block.size]
        if sum(bool(re.search(r'\w', text)) for text in context) < 4 or sum(len(text.strip()) for text in context) < 100:
            continue
        for offset in range(block.size):
            i, j = block.a + offset, block.b + offset
            if i in left_delta and j in right_delta and re.search(r'\w', right[j]):
                matches.append({'line': j + 1, 'text': right[j], 'context': right[max(0, j - 2):j + 3]})
    if matches:
        rows.append({'file': name, 'matched_lines': len(matches), 'matches': matches})
result = {'scope': 'Textual context in changed Mesa files; not an authorship or clean-room certificate. '
                  'Cross-file rewrites require manual behavioral/provenance review.',
          'base': profile['base'], 'reference_commit': reference,
          'profile_sha256': sha(a.profile.read_bytes()),
          'total': sum(row['matched_lines'] for row in rows), 'files': rows}
a.output.parent.mkdir(parents=True, exist_ok=True)
a.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'context_matches': result['total'], 'files': len(rows)}))
