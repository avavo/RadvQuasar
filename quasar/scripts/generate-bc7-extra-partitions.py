import hashlib
import itertools
import json
from pathlib import Path
import re

root=Path(__file__).resolve().parents[2]
def canonical(parts):
    remap={};return tuple(remap.setdefault(v,len(remap)) for v in parts)
def mask(seed,count):
    value=seed+(count-1)*1024
    value^=value>>15;value=value*0xeede0891&0xffffffff
    value^=value>>5;value=(value+(value<<16))&0xffffffff
    value^=value>>7;value^=value>>3;value=(value^(value<<6))&0xffffffff;value^=value>>17
    common=6 if count==3 else 5
    shifts=(4 if seed&2 else 5,common) if seed&1 else (common,4 if seed&2 else 5)
    coefficients=[((value>>(i*4))&15)**2>>shifts[i&1] for i in range(count*2)]
    return tuple(max(range(count),key=lambda j:(coefficients[2*j]*(i%4)*2+coefficients[2*j+1]*(i//4)*2+(value>>(14-4*j)))&63) for i in range(16))
text=(root/'quasar/include/quasar_bc_tables.h').read_text()
mesa=(root/'mesa/src/compiler/glsl/bc_astc_pack.h').read_text()
old2=[int(v,0) for v in re.findall(r'0x[0-9a-fA-F]+|\b\d+',mesa.split('ASTC_TABLE_BEGIN(astc_bc7_partitions, 128)',1)[1].split('ASTC_TABLE_END',1)[0])]
old3=(root/'quasar/tests/graphics/scenes/bc7-astc-partitions3.inc').read_text().split('QASTC_END',1)[0]
old3=[int(v,16) for v in re.findall(r'0x([0-9a-fA-F]+)u',old3)]
assert len(old2)==128 and len(old3)==256
values=[];records=[]
for count,label in [(2,'two'),(3,'three')]:
    source_table=text.split(f'QBC_TABLE(qbc_partition_{label}, 64)',1)[1].split('QBC_TABLE_END',1)[0]
    source_words=[int(v) for v in re.findall(r'(\d+)u',source_table)];assert len(source_words)==64
    patterns={}
    for seed in range(1024):
        parts=mask(seed,count)
        if len(set(parts))==count:patterns.setdefault(canonical(parts),(seed,parts))
    for index,word in enumerate(source_words):
        source=tuple((word>>(2*i))&3 for i in range(16))
        old=[canonical(tuple((old2[2*index+c]>>(10+i))&1 for i in range(16))) for c in range(2)] if count==2 else [canonical(tuple((old3[4*index+2*c+1]>>(2*i))&3 for i in range(16))) for c in range(2)]
        candidates=[]
        for key,(seed,parts) in patterns.items():
            if key in old:continue
            distance=min(sum(source[i]!=permutation[parts[i]] for i in range(16)) for permutation in itertools.permutations(range(count)))
            candidates.append((distance,seed,sum(v<<(2*i) for i,v in enumerate(parts))))
        chosen=sorted(candidates)[:6]
        records.append({'parts':count,'bc7_partition':index,'candidates':chosen})
        for distance,seed,word in chosen:values.extend([seed,word])
destination=root/'quasar/tests/graphics/scenes/bc7-astc-partitions-extra.inc'
destination.write_text('QASTC_TABLE(partitions_extra,1536)\n'+',\n'.join('    '+','.join(f'0x{v:08x}u' for v in values[i:i+8]) for i in range(0,len(values),8))+'\nQASTC_END;\n',newline='\n')
report={'source_algorithm':'https://github.com/ARM-software/astc-encoder/blob/5.7.0/Source/astcenc_partition_tables.cpp','script_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'output_sha256':hashlib.sha256(destination.read_bytes()).hexdigest(),'records':records}
(root/'artifacts/bcn-round3-20261017/extra-partitions.json').write_text(json.dumps(report,indent=2)+'\n')
print('EXTRA_PARTITIONS',len(values))
