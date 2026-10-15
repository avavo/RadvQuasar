"""Verify that the old diagnostic implementation was removed from the built driver."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import struct
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('source',type=Path)
p.add_argument('build',type=Path)
p.add_argument('output',type=Path)
p.add_argument('--llvm-bin',type=Path,required=True)
p.add_argument('--ninja',type=Path,required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
profile_path = root / 'quasar/radv-integration/magellan-quasar4-own-diag/profile.json'
profile = json.loads(profile_path.read_text(encoding='utf-8'))
parent = json.loads((root / 'quasar/radv-integration/magellan-quasar4-minimal/profile.json').read_text(encoding='utf-8'))
parent_record = json.loads((root / 'quasar/build-minimal-20261014/driver-build.json').read_text(encoding='utf-8'))
parent_source, parent_build = Path(parent_record['source']), Path(parent_record['build'])
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
for name,digest in profile['files_lf_sha256'].items():
    path=a.source/name
    actual=hashlib.sha256(path.read_bytes().replace(b'\r\n',b'\n')).hexdigest() if path.exists() else None
    if actual!=digest: raise ValueError('Source changed: '+name)
for name,digest in profile['patch_sha256'].items():
    if sha(profile_path.parent/name)!=digest: raise ValueError('Patch changed: '+name)
for name,digest in profile['external_quasar_inputs'].items():
    if sha(root/name)!=digest: raise ValueError('External input changed: '+name)
for name,digest in parent_record['external_quasar_inputs'].items():
    if sha(root/name)!=digest: raise ValueError('Parent Quasar input changed: '+name)
for name in profile['removed_diagnostic_modules']:
    if (a.source/name).exists() or profile['files_lf_sha256'][name] is not None:
        raise ValueError('Old diagnostic module remains: '+name)
changed=sorted(name for name,digest in profile['files_lf_sha256'].items() if parent['files_lf_sha256'].get(name)!=digest)
if changed!=profile['changed_from_parent'] or len(changed)!=33:
    raise ValueError('Unexpected replacement scope')
for name in ['src/amd/common/ac_mgfx2_kmap.h','src/amd/common/ac_mgfx2_regmap.h',
             'src/amd/vulkan/radv_xclipse_ctxinit_940.h','src/compiler/glsl/bc_decoder.glsl',
             'src/compiler/glsl/bc_astc_pack.h','src/amd/vulkan/radv_formats.c']:
    if parent['files_lf_sha256'][name]!=profile['files_lf_sha256'][name]:
        raise ValueError('Hardware/decoder dependency changed')

def resource_functions(path):
    text=path.read_text(encoding='utf-8')
    result=''
    for signature in ['static bool\nbc_hist_init(', 'void\nradv_device_finish_meta_xclipse_bc(']:
        start=text.index(signature); end=text.index('{',start)+1; depth=1
        while depth:
            depth+=(text[end]=='{')-(text[end]=='}'); end+=1
        result+=text[start:end]+'\n'
    return result.encode()

resources=resource_functions(a.source/'src/amd/vulkan/meta/radv_meta_bc_decode.c')
if resources!=resource_functions(parent_source/'src/amd/vulkan/meta/radv_meta_bc_decode.c'):
    raise ValueError('BC resource lifetime changed')
shaders=[]
for variant in ('unorm8','snorm8','f16','astc'):
    name='src/amd/vulkan/bc_decoder_'+variant+'_spv.h'
    def spv(path):
        text=path.read_text(encoding='utf-8')
        return b''.join(struct.pack('<I',int(word,16)) for word in re.findall(r'0x[0-9a-fA-F]+',text))
    before,after=spv(parent_build/name),spv(a.build/name)
    if before!=after: raise ValueError('Shader changed: '+variant)
    shaders.append({'variant':variant,'bytes':len(after),'sha256':hashlib.sha256(after).hexdigest(),'parent_byte_identical':True})
elf=a.build/'src/amd/vulkan/libvulkan_radeon.so'
symbols=subprocess.check_output([str(a.llvm_bin/'llvm-nm.exe'),'--defined-only',str(elf)],text=True)
legacy=['ac_xclipse_log_level','radv_log_msg','radv_cpushare_add','vk_xclipse_perf_enabled',
        'vk_xclipse_perf_submit','vk_xclipse_perf_wait','vk_xclipse_perf_pipeline','vk_xclipse_perf_present']
for name in legacy:
    if re.search(r'\b'+name+r'\b',symbols): raise ValueError('Legacy implementation linked: '+name)
owned=['quasar_diag_level','quasar_diag_write','quasar_profile_cpu_add','quasar_profile_submit',
       'quasar_profile_pipeline','quasar_profile_wait','quasar_profile_present','quasar_profile_flush','quasar_cpu_time_ns']
for name in owned:
    if not re.search(r'\b'+name+r'\b',symbols): raise ValueError('Own implementation missing: '+name)
data=(a.build/'vulkan.quasar.so').read_bytes()
if data[:6]!=b'\x7fELF\x02\x01' or struct.unpack_from('<HH',data,16)!=(3,183):
    raise ValueError('Expected AArch64 shared library')
dynamic=subprocess.check_output([str(a.llvm_bin/'llvm-readelf.exe'),'-d',str(a.build/'vulkan.quasar.so')],text=True)
if 'libc++_shared.so' in dynamic: raise ValueError('Unexpected shared C++ dependency')
pending=subprocess.run([str(a.ninja),'-C',str(a.build),'-n','-d','explain','src/amd/vulkan/libvulkan_radeon.so'],capture_output=True,text=True,check=True)
tasks=[re.sub(r'^\[\d+/\d+\] ','',line) for line in pending.stdout.splitlines() if re.match(r'^\[\d+/\d+\] ',line)]
allowed={'Generating src/git_sha1.h with a custom command','Linking target src/amd/vulkan/libvulkan_radeon.so'}
allowed.update('Compiling C object src/amd/vulkan/libvulkan_radeon.so.p/'+name for name in
    ['tools_radv_debug_hang.c.o','radv_device.c.o','radv_physical_device.c.o'])
if any(task not in allowed for task in tasks): raise ValueError('Pending source/configuration build work')
allowed_explanations={'ninja explain: PHONY is dirty','ninja explain: src/git_sha1.h is dirty'}
allowed_explanations.update('ninja explain: src/amd/vulkan/libvulkan_radeon.so.p/'+name+' is dirty' for name in
    ['tools_radv_debug_hang.c.o','radv_device.c.o','radv_physical_device.c.o'])
if any(line not in allowed_explanations for line in pending.stderr.splitlines() if line.startswith('ninja explain:')):
    raise ValueError('Pending build work is not solely the git identity generator')
remaining=[name for name in profile['files_lf_sha256'] if (a.source/name).is_file() and
    b'Copyright 2026 JimVulkan' in (a.source/name).read_bytes()]
if len(remaining)!=6: raise ValueError('Unexpected remaining attribution inventory')
result={'status':'PASS','gpu_tested':False,'build_up_to_date':True,'driver_sha256':hashlib.sha256(data).hexdigest(),
    'driver_bytes':len(data),'parent_driver_bytes':parent_record['driver_bytes'],
    'source_profile_sha256':sha(profile_path),'external_quasar_inputs':profile['external_quasar_inputs'],
    'removed_modules':profile['removed_diagnostic_modules'],'old_symbols_absent':legacy,'own_symbols_present':owned,
    'changed_from_parent':changed,'retained_spirv':shaders,'bc_resource_functions_byte_identical':True,
    'bc_resource_function_sha256':hashlib.sha256(resources).hexdigest(),'remaining_explicit_jim_copyright_files':remaining,
    'unstripped_driver_sha256':sha(elf),'phony_git_sha_tasks_only':bool(tasks)}
a.output.parent.mkdir(parents=True,exist_ok=True)
a.output.write_text(json.dumps(result,indent=2)+'\n')
print(f'quasar_diagnostics_replacement=PASS removed_modules=6 old_symbols=0 driver_bytes={len(data)}')
