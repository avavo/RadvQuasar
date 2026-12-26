"""Test the prototype compute encoder and record the independent native HDR sampling limit."""
import argparse
import hashlib
import importlib.util
import json
import math
import os
from pathlib import Path
import re
import shlex
import struct
import subprocess
import uuid

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--session',type=Path,required=True)
p.add_argument('--output',type=Path)
p.add_argument('--driver',type=Path,required=True)
p.add_argument('--adb',type=Path,required=True)
p.add_argument('--serial',default=os.environ.get('QUASAR_ADB_SERIAL'))
p.add_argument('--ndk',type=Path,required=True)
p.add_argument('--glslang',type=Path,required=True)
p.add_argument('--astcenc',type=Path,required=True)
a=p.parse_args();assert a.serial,'Select an ADB device.'
root=Path(__file__).resolve().parents[2];session=a.session.resolve()
out=a.output.resolve() if a.output else session/'device'
out.mkdir(exist_ok=False);sha=lambda data:hashlib.sha256(data).hexdigest()
host=json.loads((session/'results.json').read_bytes());assert host['status']=='PASS'
for name,digest in host['source_lf_sha256'].items():
    assert sha((root/name).read_bytes().replace(b'\r\n',b'\n'))==digest,name
driver=a.driver.resolve();build=json.loads((root/'docs/reports/astc-optimization-20261019/build.json').read_bytes())
assert sha(driver.read_bytes())==build['stripped']['sha256']
adb=[str(a.adb),'-s',a.serial]
def shell(command):return subprocess.check_output([*adb,'shell',command],text=True,timeout=55)
def state():
    counters={k:int(v) for k,v in re.findall(r'"(GHG_S|GPF_S|GTO_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"',shell('cat /sys/kernel/gpu/gpu_info'))}
    assert len(counters)==6
    battery=shell('dumpsys battery')
    return {'faults':counters,'gpu_c':float(shell('cat /sys/kernel/gpu/gpu_tmu').split()[0]),
        'battery_c':int(re.search(r'^\s*temperature:\s*(\d+)',battery,re.M)[1])/10,
        'battery_percent':int(re.search(r'^\s*level:\s*(\d+)',battery,re.M)[1])}
def command(name,args):
    r=subprocess.run([str(v) for v in args],cwd=root,capture_output=True,text=True,timeout=55)
    (out/(name+'.log')).write_text(r.stdout+r.stderr,encoding='utf-8',newline='\n')
    assert r.returncode==0,r.stdout+r.stderr
compiler=a.ndk/'toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
sources=['vk-astc-hdr-query','vk-astc-hdr-probe','vk-bc6-astc-hdr-compute']
for name in sources:
    command(name+'-build',[compiler,'-std=c11','-O2','-Wall','-Wextra','-Werror','-Imesa/include',
        root/'quasar/tools'/(name+'.c'),'-ldl','-lm','-o',out/name])
for name in ['fstri.vert','tex.frag']:
    command(name+'-build',[a.glslang,'--target-env','vulkan1.1','-V',root/'quasar/tests/graphics/scenes'/name,
        '-o',out/(name+'.spv')])
remote='/data/local/tmp/quasar-hdr-'+uuid.uuid4().hex[:10]
assert shell('getprop ro.product.model').strip()=='SM-S926B'
assert shell('test ! -e '+shlex.quote(remote)+' && echo fresh').strip()=='fresh'
shell('mkdir '+shlex.quote(remote))
files={name:out/name for name in sources}
files.update({'parent.so':driver,'encoder.spv':session/'encoder.spv',
    'gpu-input.bin':session/'gpu-input.bin','gpu-expected.bin':session/'gpu-expected.bin',
    'fstri.vert.spv':out/'fstri.vert.spv','tex.frag.spv':out/'tex.frag.spv'})
for name,path in files.items():
    command('push-'+name,[*adb,'push',path,remote+'/'+name])
    assert shell('sha256sum '+shlex.quote(remote+'/'+name)).split()[0]==sha(path.read_bytes()),name
shell('chmod 700 '+' '.join(shlex.quote(remote+'/'+n) for n in sources))
initial=state();records=[]
def run(name,probe,args,expected_exit):
    before=state();assert before['faults']==initial['faults']
    cmd='MESA_SHADER_CACHE_DISABLE=true timeout 45 '+shlex.join([remote+'/'+probe,*args])
    r=subprocess.run([*adb,'shell',cmd],capture_output=True,text=True,timeout=55)
    text=r.stdout+r.stderr;(out/(name+'.log')).write_text(text,encoding='utf-8',newline='\n')
    after=state();assert after['faults']==before['faults']
    assert r.returncode==expected_exit,text
    records.append({'name':name,'exit_code':r.returncode,'before':before,'after':after,
        'log_sha256':sha((out/(name+'.log')).read_bytes())})
    return text
stock=run('query-stock','vk-astc-hdr-query',['system'],0)
parent=run('query-quasar','vk-astc-hdr-query',[remote+'/parent.so'],0)
diagnostic=run('hdr-payload-in-ldr-view','vk-astc-hdr-probe',[remote+'/parent.so',remote,'ldr'],1)
assert 'guard_violations=0' in diagnostic
compute=run('encoder-compute','vk-bc6-astc-hdr-compute',[remote+'/parent.so',remote,
    remote+'/gpu-input.bin',remote+'/gpu-expected.bin',remote+'/gpu-actual.bin'],0)
assert 'wrong_bytes=0 guard_violations=0' in compute and 'bc6_astc_hdr_compute=PASS' in compute
command('pull-output',[*adb,'pull',remote+'/gpu-actual.bin',out/'gpu-actual.bin'])
actual=(out/'gpu-actual.bin').read_bytes();expected=(session/'gpu-expected.bin').read_bytes()
assert actual==expected
accepted=[actual[pos:pos+16] for pos in range(0,len(actual),32) if struct.unpack_from('<I',actual,pos+16)[0]]
assert accepted
columns=16;rows=(len(accepted)+columns-1)//columns;padding=rows*columns-len(accepted)
data=accepted+[accepted[-1]]*padding;width,height=columns*4,rows*4
header=bytearray([0x13,0xab,0xa1,0x5c,4,4,1,0,0,0,0,0,0,1,0,0])
header[7:10]=width.to_bytes(3,'little');header[10:13]=height.to_bytes(3,'little')
(out/'gpu-corpus.astc').write_bytes(header+b''.join(data))
command('gpu-arm-decode',[a.astcenc,'-dh',out/'gpu-corpus.astc',out/'gpu-decoded.exr','-silent'])
spec=importlib.util.spec_from_file_location('hdr_exr',root/'quasar/scripts/astc-hdr-exr.py')
exr=importlib.util.module_from_spec(spec);spec.loader.exec_module(exr)
decoded,w,h=exr.read_half_rgba(out/'gpu-decoded.exr');assert (w,h)==(width,height)
peak=0.0
for pos in range(0,len(decoded),8):
    values=struct.unpack_from('<eeee',decoded,pos)
    assert all(math.isfinite(v) and v>=0 for v in values) and values[3]==1.0
    peak=max(peak,*values[:3])
assert peak>1.0
def query_record(text):
    m=re.search(r'astc_hdr_query ldr=(\d+) hdr=(\d+)',text);assert m
    return {'ldr':bool(int(m[1])),'hdr':bool(int(m[2])),
        'formats':[{'format':int(f),'sampled':bool(int(s)),'linear_filter':bool(int(l)),'transfer_dst':bool(int(t))}
            for f,s,l,t in re.findall(r'astc_hdr_format format=(\d+) sampled=(\d+) linear_filter=(\d+) transfer_dst=(\d+)',text)]}
result={'status':'PASS','scope':'Prototype encoder GPU execution; native HDR sampling is separately unavailable in these driver queries.',
    'encoder_gpu_tested':True,'integrated_driver':False,'games_tested':False,
    'native_hdr_sampling_validated':False,'stock':query_record(stock),'quasar':query_record(parent),
    'ldr_view_diagnostic':'HDR payload returned the LDR error color. This is not a native HDR conformance test or proof of physical hardware incapability.',
    'gpu_cases':len(actual)//32,'gpu_bytes_match_host':True,'guards_intact':True,
    'gpu_arm_valid_blocks':len(accepted),'gpu_arm_padding_blocks':padding,'gpu_arm_decoded_peak':peak,
    'thermal_stop_enabled':False,'battery_stop_enabled':False,'initial':initial,'final':state(),'runs':records,
    'driver_sha256':sha(driver.read_bytes()),'file_sha256':{n:sha(path.read_bytes()) for n,path in files.items()},
    'runner_lf_sha256':sha(Path(__file__).read_bytes().replace(b'\r\n',b'\n')),
    'host_result_sha256':sha((session/'results.json').read_bytes()),'oracle_sha256':sha(a.astcenc.read_bytes())}
(out/'results.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({'status':'PASS','gpu_cases':result['gpu_cases'],'arm_gpu_blocks':len(accepted),
    'native_hdr_sampling_validated':False,'stock_hdr':result['stock']['hdr'],'quasar_hdr':result['quasar']['hdr'],
    'initial':initial,'final':result['final']}))
