import itertools
import json
from pathlib import Path
import re

root=Path(__file__).resolve().parents[2]
text=(root/'quasar/include/quasar_bc_tables.h').read_text()
table=text.split('QBC_TABLE(qbc_partition_three, 64)',1)[1].split('QBC_TABLE_END',1)[0]
bc7=[int(v) for v in re.findall(r'(\d+)u',table)]
assert len(bc7)==64

def mask(seed):
    value=seed+2048
    value^=value>>15;value=value*0xeede0891&0xffffffff
    value^=value>>5;value=(value+(value<<16))&0xffffffff
    value^=value>>7;value^=value>>3;value=(value^(value<<6))&0xffffffff;value^=value>>17
    shifts=(4 if seed&2 else 5,6) if seed&1 else (6,4 if seed&2 else 5)
    coef=[((value>>(i*4))&15)**2>>shifts[i&1] for i in range(6)]
    parts=[]
    for i in range(16):
        x,y=(i%4)*2,(i//4)*2
        scores=[(coef[2*j]*x+coef[2*j+1]*y+(value>>(14-4*j)))&63 for j in range(3)]
        parts.append(max(range(3),key=lambda j:scores[j]))
    return parts

patterns={}
for seed in range(1024):
    parts=mask(seed)
    if len(set(parts))!=3:continue
    remap={};canonical=tuple(remap.setdefault(v,len(remap)) for v in parts)
    patterns.setdefault(canonical,(seed,parts))
records=[];values=[]
for index,word in enumerate(bc7):
    source=[(word>>(2*i))&3 for i in range(16)]
    candidates=[]
    for seed,parts in patterns.values():
        distance=min(sum(source[i]!=perm[parts[i]] for i in range(16)) for perm in itertools.permutations(range(3)))
        candidates.append((distance,seed,sum(part<<(2*i) for i,part in enumerate(parts))))
    best=sorted(candidates)[:2]
    records.append({'bc7_partition':index,'candidates':[{'distance':d,'seed':s,'mask':m} for d,s,m in best]})
    for distance,seed,word in best:values.extend([seed,word])
output=root/'quasar/tests/graphics/scenes/bc7-astc-partitions3.inc'
output.write_text('QASTC_TABLE(partitions3,256)\n'+',\n'.join('    '+','.join(f'0x{v:08x}u' for v in values[i:i+8]) for i in range(0,len(values),8))+'\nQASTC_END;\n',newline='\n')
quant_tables=[]
for count,bits,multiplier in [(12,2,93),(40,3,26)]:
    decoded=[]
    for code in range(count):
        a=(code&1)*511
        b=((code>>1)&1)*278 if count==12 else ((code>>1)&1)*130+((code>>2)&1)*261
        value=(a&128)|(((code>>bits)*multiplier+b)^a)>>2
        decoded.append((value,code))
    decoded.sort()
    assert len({v for v,c in decoded})==count
    for label,values_ in [('value',[v for v,c in decoded]),('code',[c for v,c in decoded])]:
        quant_tables.append(f'QASTC_TABLE(color{count}_{label},{count})\n    '+','.join(f'{v}u' for v in values_)+'\nQASTC_END;\n')
with output.open('a',newline='\n') as f:f.write(''.join(quant_tables))
folder=root/'artifacts/bcn-followup-20261017';folder.mkdir(exist_ok=True,parents=True)
(folder/'partitions3.json').write_text(json.dumps({'exact_matches':sum(r['candidates'][0]['distance']==0 for r in records),'records':records},indent=2)+'\n')
print('EXACT_3_PARTITION_MATCHES',sum(r['candidates'][0]['distance']==0 for r in records))
