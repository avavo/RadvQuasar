"""Record third-round deduplication separately from runtime reimplementation."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path

p=argparse.ArgumentParser(description=__doc__)
for name in ['before','after','host','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--native',type=Path)
p.add_argument('--bcn',type=Path)
a=p.parse_args();root=Path(__file__).resolve().parents[2]
before,after,host=(json.loads(path.read_bytes()) for path in [a.before,a.after,a.host])
remaining=Counter((f['file'],m['text'].strip()) for f in after['files'] for m in f['matches'])
dependency_files={'src/amd/common/ac_cmdbuf.c','src/amd/vulkan/radv_queue.c',
    'src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c','src/amd/vulkan/winsys/amdgpu/radv_amdgpu_cs.c'}
rows=[]
for file in before['files']:
    present={s.strip() for s in (root/'mesa'/file['file']).read_text(encoding='utf-8').splitlines()}
    for fragment in file['matches']:
        key=(file['file'],fragment['text'].strip())
        if remaining[key]:decision='still_detected';remaining[key]-=1
        elif file['file']=='include/android_stub/sync/sync.h':decision='duplicate_header_forwarded'
        elif key[1].startswith(('#include','#ifdef','#endif')) and file['file'] in dependency_files:decision='unused_dependency_removed'
        elif key[1] in present:decision='text_preserved_outside_detector_context'
        else:decision='implementation_replaced'
        rows.append({'file':'mesa/'+file['file'],'prior_line':fragment['line'],'text':fragment['text'],'decision':decision})
assert host['status']=='PASS' and not host['gpu_work_submitted']
native=json.loads(a.native.read_bytes()) if a.native else None
bcn=json.loads(a.bcn.read_bytes()) if a.bcn else None
if native:
    assert native['status']=='PASS' and len(native['runs'])==21
    assert all(r['status']=='PASS' and r['exit_code']==0 and r['before']['faults']==r['after']['faults']==native['initial']['faults'] for r in native['runs'])
if bcn:
    assert native and bcn['status']=='A_B_IDENTICAL' and len(bcn['pairs'])==28
    assert bcn['file_sha256']['candidate.so']==native['file_sha256']['candidate.so']
    assert all(row['status']=='A_B_IDENTICAL' and row['runs'][0]['pixel_sha256']==row['runs'][1]['pixel_sha256'] for row in bcn['pairs'])
canonical=root/'mesa/include/android_stub/android/sync.h'
result={'date':'2026-10-19','before_matches':before['total'],'after_matches':after['total'],
    'before_files':len(before['files']),'after_files':len(after['files']),
    'decisions':dict(Counter(r['decision'] for r in rows)),'new_matches':sum(remaining.values()),
    'canonical_android_header':{'path':canonical.relative_to(root).as_posix(),
        'sha256':hashlib.sha256(canonical.read_bytes()).hexdigest(),'notices_preserved':True},
    'host_results':host['result'],'header_forwarding':host['header_forwarding'],
    'device_tested':native is not None,'bcn_pairs_tested':bcn is not None,'games_tested':False,
    'limits':['The 33-line canonical-header forwarding change removes a duplicate Google/Android header, not Jim-authored algorithmic code.',
              'Unused includes and detector context are counted separately from replaced implementation.',
              'Matching-byte BCn pairs preserve the previous output; they do not prove new quality bounds or fix previous loss/alias limits.',
              'No exclusive-authorship percentage, clean-room origin or game/FPS claim is made.'],
    'input_sha256':{path.name:hashlib.sha256(path.read_bytes()).hexdigest() for path in [a.before,a.after,a.host,*([a.native] if a.native else []),*([a.bcn] if a.bcn else [])]},
    'fragments':rows}
a.output.parent.mkdir(parents=True,exist_ok=True)
a.output.write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({'after_matches':after['total'],'decisions':result['decisions']}))
