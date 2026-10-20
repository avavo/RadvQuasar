"""Inventory short exact code lines independently of the multi-line overlap threshold."""
import argparse
import ast
from bisect import bisect_right
from collections import defaultdict
import difflib
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tarfile

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--profile',type=Path,required=True)
p.add_argument('--archive',type=Path,required=True)
p.add_argument('--reference',type=Path,required=True)
p.add_argument('--candidate-root',type=Path)
p.add_argument('--output',type=Path,required=True)
a=p.parse_args()
repo=Path(__file__).resolve().parents[2]
root=a.candidate_root or repo
profile=json.loads(a.profile.read_bytes())
sha=lambda data:hashlib.sha256(data).hexdigest()
commit='e4b202ed06e1cf0170d436e01b0ff633036de7d6'
assert subprocess.check_output(['git','-C',str(a.reference),'rev-parse','HEAD'],text=True).strip()==commit
assert not subprocess.check_output(['git','-C',str(a.reference),'status','--porcelain','--untracked-files=no'],text=True).strip()
assert sha(a.archive.read_bytes())==profile['upstream_archive_sha256']
lexer_source=(repo/'quasar/scripts/audit-port-cross-file.py').read_bytes()
tree=ast.parse(lexer_source)
nodes=[node for node in tree.body if
       (isinstance(node,ast.FunctionDef) and node.name=='lex') or
       (isinstance(node,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='lexer' for t in node.targets))]
assert len(nodes)==2
namespace={'re':re,'bisect_right':bisect_right}
exec(compile(ast.Module(body=nodes,type_ignores=[]),'<checked-local-lexer>','exec'),namespace)
lex=namespace['lex']
names=set(profile['changed_or_added_mesa_files'])|{n.removeprefix('mesa/') for n in profile['removed_repository_inputs']}
base={}
with tarfile.open(a.archive,'r|gz') as tf:
    for member in tf:
        name='/'.join(member.name.split('/')[1:])
        if name in names and member.isfile():
            base[name]=tf.extractfile(member).read().decode(errors='replace').replace('\r\n','\n')
def code_lines(text):
    tokens,lines=lex(text)
    result=defaultdict(list)
    for token,line in zip(tokens,lines):result[line].append(token)
    return {line:tuple(tokens) for line,tokens in result.items()}
upstream=set(tokens for text in base.values() for tokens in code_lines(text).values())
added=defaultdict(list)
for name in sorted(names):
    path=a.reference/name
    if not path.is_file() or path.suffix not in {'.c','.h','.cpp','.glsl'}:continue
    text=path.read_text(encoding='utf-8',errors='replace')
    changed=set()
    for tag,_,_,begin,end in difflib.SequenceMatcher(None,base.get(name,'').splitlines(),text.splitlines(),autojunk=False).get_opcodes():
        if tag in ['insert','replace']:changed.update(range(begin,end))
    for line,tokens in code_lines(text).items():
        if line in changed and len(tokens)>=10 and len(' '.join(tokens))>=50 and tokens not in upstream:
            added[tokens].append({'file':name,'line':line+1})
rows=[];checked={}
for name,expected in sorted(profile['repository_inputs_sha256'].items()):
    if not (name in {'mesa/'+n for n in names} or name.startswith(('quasar/include/','quasar/src/','quasar/shaders/'))):continue
    path=root/name
    if path.suffix not in {'.c','.h','.cpp','.glsl','.comp'}:continue
    data=path.read_bytes().replace(b'\r\n',b'\n')
    assert sha(data)==expected,name
    checked[name]=expected
    for line,tokens in code_lines(data.decode()).items():
        if tokens in added:
            rows.append({'file':name,'line':line+1,'tokens':' '.join(tokens),'reference':added[tokens]})
result={'scope':'Short exact normalized lines in changed Mesa and all pinned Quasar C/C++/GLSL modules; not a provenance certificate.',
    'method':{'minimum_tokens':10,'minimum_normalized_characters':50,'exclude_scoped_upstream_lines':True,
              'comments_and_whitespace_ignored':True,'identifiers_and_strings_retained':True},
    'limits':['An individual line may be a mandatory interface, format constant, standard expression or executable scaffolding.',
              'Renamed or restructured code may not match; each finding needs manual contextual review.',
              'Does not measure Jim-authored routines, percentage of the driver or exclusive authorship.'],
    'profile_sha256':sha(a.profile.read_bytes()),'reference_commit':commit,
    'lexer_source_sha256':sha(lexer_source),'candidate_lf_sha256':checked,
    'matches':len(rows),'rows':rows}
a.output.parent.mkdir(parents=True,exist_ok=True)
a.output.write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({'candidate_files':len(checked),'short_matching_lines':len(rows)}))
