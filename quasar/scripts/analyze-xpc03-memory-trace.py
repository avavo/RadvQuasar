#!/usr/bin/env python3
"""Offline analyzer for RADV_XCLIPSE_MEMORY_TRACE logs.

Tracks image and VkDeviceMemory lifetimes event-by-event, reports exact observed
peak live allocation, end-of-trace state, per-format totals and malformed/duplicate
lifecycle events. It does not infer GPU cache hit rates, bandwidth, latency, or
hardware occupancy from allocation traces.
"""
import argparse
from collections import defaultdict
import json
import re
from pathlib import Path

IMAGE = re.compile(r'create image=(\S+) format=(\d+) extent=(\d+)x(\d+)x(\d+) mips=(\d+) layers=(\d+) size=(\d+) planes=(\d+) p0=(\d+) p1=(\d+) target=(\d+)')
ALLOC = re.compile(r'allocate memory=(\S+) size=(\d+) bo_size=(\d+) type=(\d+) dedicated_image=(\S+)')
DESTROY_IMAGE = re.compile(r'destroy image=(\S+)')
FREE_MEMORY = re.compile(r'free memory=(\S+)')
FORMATS = {9:'R8_UNORM',16:'R8G8_UNORM',37:'R8G8B8A8_UNORM',43:'R8G8B8A8_SRGB',44:'B8G8R8A8_UNORM',50:'B8G8R8A8_SRGB',64:'A2B10G10R10_UNORM',76:'R16_SFLOAT',83:'R16G16_SFLOAT',91:'R16G16B16A16_UNORM',97:'R16G16B16A16_SFLOAT',98:'R32_UINT',100:'R32_SFLOAT',103:'R32G32_SFLOAT',109:'R32G32B32A32_SFLOAT',124:'D16_UNORM',126:'D32_SFLOAT',129:'D24_UNORM_S8_UINT',130:'D32_SFLOAT_S8_UINT',131:'BC1_RGB_UNORM',133:'BC1_RGBA_UNORM',135:'BC2_UNORM',137:'BC3_UNORM',139:'BC4_UNORM',141:'BC5_UNORM',143:'BC6H_UFLOAT',145:'BC7_UNORM',157:'ASTC_4x4_UNORM'}

def snapshot(images, memory):
    by_format=defaultdict(lambda:{'count':0,'bytes':0,'stored_bytes':0,'decoded_bytes':0})
    for item in images.values():
        key=FORMATS.get(item['format'],f"VkFormat({item['format']})")
        if item['planes']>1:
            key += '->'+FORMATS.get(item['target'],f"VkFormat({item['target']})")
        row=by_format[key]; row['count']+=1; row['bytes']+=item['size']
        if item['planes']>1:
            row['stored_bytes']+=item['p0']; row['decoded_bytes']+=item['p1']
    return {'live_device_memory_bytes':sum(x['bo_size'] for x in memory.values()),
            'live_device_memory_objects':len(memory),
            'live_image_bytes':sum(x['size'] for x in images.values()),
            'live_images':len(images),
            'formats':[{'format':k,**v} for k,v in sorted(by_format.items(),key=lambda x:-x[1]['bytes'])]}

def analyze(path):
    images={}; memory={}; peak=None; peak_line=0; peak_bytes=0
    stats={'lines':0,'image_create':0,'image_destroy':0,'memory_allocate':0,'memory_free':0,
           'duplicate_image_create':0,'destroy_unknown_image':0,'duplicate_memory_allocate':0,
           'free_unknown_memory':0,'unrecognized_lines':0}
    with open(path,encoding='utf-8',errors='replace') as stream:
        for number,line in enumerate(stream,1):
            stats['lines']=number
            m=IMAGE.search(line)
            if m:
                handle=m.group(1)
                if handle in images: stats['duplicate_image_create']+=1
                fmt,w,h,d,mips,layers,size,planes,p0,p1,target=map(int,m.groups()[1:])
                images[handle]={'format':fmt,'width':w,'height':h,'depth':d,'mips':mips,'layers':layers,'size':size,'planes':planes,'p0':p0,'p1':p1,'target':target}
                stats['image_create']+=1
            else:
                m=DESTROY_IMAGE.search(line)
                if m:
                    if images.pop(m.group(1),None) is None: stats['destroy_unknown_image']+=1
                    stats['image_destroy']+=1
                else:
                    m=ALLOC.search(line)
                    if m:
                        handle=m.group(1)
                        if handle in memory: stats['duplicate_memory_allocate']+=1
                        _,size,bo_size,mem_type,dedicated=m.groups()
                        memory[handle]={'size':int(size),'bo_size':int(bo_size),'type':int(mem_type),'dedicated':dedicated!='0x0'}
                        stats['memory_allocate']+=1
                    else:
                        m=FREE_MEMORY.search(line)
                        if m:
                            if memory.pop(m.group(1),None) is None: stats['free_unknown_memory']+=1
                            stats['memory_free']+=1
                        elif any(token in line for token in ('create image=','allocate memory=','destroy image=','free memory=')):
                            stats['unrecognized_lines']+=1
            current=sum(x['bo_size'] for x in memory.values())
            if current>peak_bytes:
                peak_bytes=current; peak_line=number; peak=snapshot(images,memory)
    return {'schema':'quasar-xpc03-memory-trace-v1','statistics':stats,
            'peak':{'line':peak_line,**(peak or snapshot({},{}))},
            'end':snapshot(images,memory),
            'unreleased_memory_handles':sorted(memory),
            'undestroyed_image_handles':sorted(images),
            'interpretation':{'cache_hit_rate':'not_available_from_this_trace',
             'bandwidth':'not_measured','latency':'not_measured','gpu_busy':'not_measured',
             'note':'Allocation lifetime is not a measurement of L1/L2/texture-cache behavior.'}}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('trace',type=Path); p.add_argument('--json',type=Path)
    a=p.parse_args(); result=analyze(a.trace); output=json.dumps(result,indent=2)+'\n'
    if a.json: a.json.write_text(output,encoding='utf-8')
    print(output,end='')
    if result['statistics']['unrecognized_lines'] or result['statistics']['duplicate_memory_allocate'] or result['statistics']['duplicate_image_create']:
        return 2
    return 0
if __name__=='__main__': raise SystemExit(main())
