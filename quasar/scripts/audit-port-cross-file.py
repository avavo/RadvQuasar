"""Locate exact code windows across changed Mesa and Quasar modules; similarity is not authorship."""
import argparse
from bisect import bisect_right
from collections import defaultdict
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
p.add_argument('--candidate-root', type=Path, help='Optional snapshot root; source hashes must still match the selected profile.')
a = p.parse_args()
root = a.candidate_root or Path(__file__).resolve().parents[2]
profile = json.loads(a.profile.read_bytes())
sha = lambda data: hashlib.sha256(data).hexdigest()
reference_commit = 'e4b202ed06e1cf0170d436e01b0ff633036de7d6'
if subprocess.check_output(['git','-C',str(a.reference),'rev-parse','HEAD'],text=True).strip() != reference_commit:
    raise RuntimeError('Wrong pinned reference revision')
if subprocess.check_output(['git','-C',str(a.reference),'status','--porcelain','--untracked-files=no'],text=True).strip():
    raise RuntimeError('Reference checkout has tracked changes')
if sha(a.archive.read_bytes()) != profile['upstream_archive_sha256']:
    raise RuntimeError('Wrong upstream archive')
extensions = {'.c','.h','.cpp','.glsl','.comp'}
names = set(profile['changed_or_added_mesa_files'])
names |= {n.removeprefix('mesa/') for n in profile['removed_repository_inputs']}
names |= {'src/amd/common/ac_titan_kmap.h','src/amd/common/ac_titan_regmap.h',
          'src/amd/vulkan/radv_xclipse_ctxinit_530.h','src/amd/vulkan/radv_xclipse.h'}
base = {}
with tarfile.open(a.archive,'r|gz') as tf:
    for member in tf:
        name = '/'.join(member.name.split('/')[1:])
        if name in names and member.isfile():
            base[name] = tf.extractfile(member).read().decode(errors='replace').replace('\r\n','\n')

lexer = re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|/\*.*?\*/|//[^\n]*|\w+|[^\s\w]',re.S)

def lex(text):
    newlines = [i for i,c in enumerate(text) if c=='\n']
    tokens, lines = [], []
    for match in lexer.finditer(text):
        token = match[0]
        if token.startswith(('/*','//')):
            continue
        tokens.append(token)
        lines.append(bisect_right(newlines,match.start()))
    return tokens, lines

width, minimum = 40, 12
windows = defaultdict(list)
reference_hashes = {}
for name in sorted(names):
    path = a.reference/name
    if not path.is_file() or path.suffix not in extensions:
        continue
    data = path.read_bytes().replace(b'\r\n',b'\n')
    reference_hashes[name] = sha(data)
    text = data.decode(errors='replace')
    changed = set()
    for tag,_,_,begin,end in difflib.SequenceMatcher(None,base.get(name,'').splitlines(),text.splitlines(),autojunk=False).get_opcodes():
        if tag in ('insert','replace'):
            changed.update(range(begin,end))
    tokens, lines = lex(text)
    prefix = [0]
    for line in lines:
        prefix.append(prefix[-1]+(line in changed))
    for i in range(len(tokens)-width+1):
        if prefix[i+width]-prefix[i]>=minimum:
            windows[tuple(tokens[i:i+width])].append((name,i))
for text in base.values():
    tokens,_ = lex(text)
    for i in range(len(tokens)-width+1):
        windows.pop(tuple(tokens[i:i+width]),None)

mesa_names = {'mesa/'+n for n in names}
checked, rows = {}, []
for name,expected in sorted(profile['repository_inputs_sha256'].items()):
    if name not in mesa_names and not name.startswith(('quasar/include/','quasar/src/','quasar/shaders/')):
        continue
    path = root/name
    if path.suffix not in extensions:
        continue
    data = path.read_bytes().replace(b'\r\n',b'\n')
    if sha(data)!=expected:
        raise RuntimeError('Source identity mismatch: '+name)
    checked[name] = expected
    tokens, lines = lex(data.decode(errors='replace'))
    hits = defaultdict(list)
    for i in range(len(tokens)-width+1):
        for old_name,old_index in windows.get(tuple(tokens[i:i+width]),[]):
            hits[old_name].append((i,old_index))
    for old_name,positions in hits.items():
        spans = []
        for i,j in sorted(positions):
            if spans and i<=spans[-1]['end_token']:
                spans[-1]['end_token'] = max(i+width,spans[-1]['end_token'])
            else:
                spans.append({'start_token':i,'end_token':i+width,'reference_start_token':j})
        for span in spans:
            span['line'] = lines[span['start_token']]+1
            span['tokens'] = ' '.join(tokens[span['start_token']:span['end_token']])
        rows.append({'file':name,'reference':old_name,'spans':spans})
result = {'scope':'Changed Mesa C/C++/GLSL plus all pinned Quasar include/src/shader files; exact cross-file lexical windows, identifiers retained.',
    'method':{'window_tokens':width,'minimum_tokens_on_changed_reference_lines':minimum,
              'exclude_windows_found_in_scoped_upstream_files':True,'strip_comments_and_whitespace':True,
              'strings_retained':True},
    'limits':['Changed lines can include upstream tokens; each hit needs manual review.',
              'Shorter, renamed or structurally rewritten code may not match.',
              'This is not an authorship, clean-room, or zero-Jim certificate.'],
    'profile':profile['profile'],'profile_sha256':sha(a.profile.read_bytes()),
    'reference_commit':reference_commit,'upstream_archive_sha256':profile['upstream_archive_sha256'],
    'reference_files':len(reference_hashes),'candidate_files':len(checked),
    'reference_lf_sha256':reference_hashes,'candidate_lf_sha256':checked,
    'matching_pairs':len(rows),'spans':sum(len(r['spans']) for r in rows),'matches':rows}
a.output.parent.mkdir(parents=True,exist_ok=True)
a.output.write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:result[k] for k in ['reference_files','candidate_files','matching_pairs','spans']}))
