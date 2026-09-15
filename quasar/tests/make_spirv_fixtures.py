"""Create exclusive negative SPIR-V fixtures from the controlled +66 module."""
import argparse
import hashlib
import json
import struct
from pathlib import Path

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('source',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    data=args.source.read_bytes()
    words=list(struct.unpack('<%dI'%(len(data)//4),data))
    instructions=[]
    at=5
    while at<len(words):
        count=words[at]>>16
        if not count or at+count>len(words): raise ValueError('Invalid fixture source')
        instructions.append((at,words[at]&65535,count))
        at+=count
    def one(op,predicate=lambda p:True):
        matches=[at for at,code,count in instructions if code==op and predicate(words[at:at+count])]
        if len(matches)!=1: raise ValueError(f'Expected one matching instruction {op}')
        return matches[0]
    cases={}
    for name,at,value in [
        ('subtract',one(128),(5<<16)|130),
        ('binding1',one(71,lambda p:p[2]==33)+3,1),
        ('local2',one(16)+3,2),
        ('index17',one(43,lambda p:p[3]==16)+3,17),
        ('constant67',one(43,lambda p:p[3]==66)+3,67),
        ('bad-magic',0,0),
        ('bad-word-count',5,0xffff0011),
    ]:
        variant=words.copy();variant[at]=value
        cases[name]=struct.pack('<%dI'%len(variant),*variant)
    store=one(62)
    variant=words[:store]+words[store+3:]
    cases['missing-store']=struct.pack('<%dI'%len(variant),*variant)
    variant=words[:store]+words[store:store+3]+words[store:]
    cases['extra-store']=struct.pack('<%dI'%len(variant),*variant)
    cases['truncated']=data[:-1]
    args.output.mkdir(exist_ok=False)
    records=[]
    for name,variant in cases.items():
        with (args.output/(name+'.spv')).open('xb') as stream: stream.write(variant)
        records.append({'name':name,'bytes':len(variant),'sha256':hashlib.sha256(variant).hexdigest()})
    with (args.output/'manifest.json').open('x',encoding='utf-8') as stream:
        json.dump({'source_sha256':hashlib.sha256(data).hexdigest(),'fixtures':records},stream,indent=2)
        stream.write('\n')

if __name__=='__main__': main()
