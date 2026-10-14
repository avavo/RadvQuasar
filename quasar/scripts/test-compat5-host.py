"""Run host safety tests against exact driver C, without a GPU or ADB."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('source', type=Path)
args = p.parse_args()
repo = Path(__file__).resolve().parents[2]
out = repo / 'quasar/build-occlusion-20261013/host-tests'
out.mkdir(parents=True, exist_ok=True)
path = args.source / 'src/vulkan/runtime/vk_drm_syncobj.c'
text = path.read_text()
start = text.index('static VkResult\nvk_drm_syncobj_export_sync_file(')
brace = text.index('{', start)
depth = 1
end = brace+1
while depth:
    depth += (text[end]=='{') - (text[end]=='}')
    end += 1
function = text[start:end] + '\n'
(out/'tested_guard.inc').write_text(function, newline='\n')
zig = 'C:/Users/usuario/tools/zigx/zig-x86_64-windows-0.15.2/zig.exe'
binary = out/'sync-file-guard.exe'
subprocess.run([zig,'cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-I'+str(out),str(repo/'quasar/tests/sync_file_export_guard_host.c'),'-o',str(binary)], check=True)
r = subprocess.run([str(binary)],capture_output=True,text=True,check=True)
(out/'sync-file-guard.log').write_text(r.stdout)
print(r.stdout,end='')
android_path = args.source / 'src/vulkan/runtime/vk_android.c'
android_text = android_path.read_text()
start = android_text.index('VKAPI_ATTR VkResult VKAPI_CALL\nvk_common_QueueSignalReleaseImageANDROID(')
brace = android_text.index('{', start)
depth = 1
end = brace+1
while depth:
    depth += (android_text[end]=='{') - (android_text[end]=='}')
    end += 1
android_function = android_text[start:end]+'\n'
(out/'tested_release.inc').write_text(android_function, newline='\n')
release_binary = out/'android-release.exe'
subprocess.run([zig,'cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-I'+str(out),'-I'+str(args.source/'include'),
    str(repo/'quasar/tests/android_release_host.c'),'-o',str(release_binary)],check=True)
release_result = subprocess.run([str(release_binary)],capture_output=True,text=True,check=True)
(out/'android-release.log').write_text(release_result.stdout)
print(release_result.stdout,end='')
start = android_text.index('uint64_t\nvk_android_get_front_buffer_usage(void)')
brace = android_text.index('{', start)
depth = 1
end = brace+1
while depth:
    depth += (android_text[end]=='{') - (android_text[end]=='}')
    end += 1
front_function = android_text[start:end]+'\n'
(out/'tested_front_buffer.inc').write_text(front_function, newline='\n')
front_binary = out/'front-buffer.exe'
subprocess.run([zig,'cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-I'+str(out),
    str(repo/'quasar/tests/front_buffer_usage_host.c'),'-o',str(front_binary)],check=True)
front_result = subprocess.run([str(front_binary)],capture_output=True,text=True,check=True)
(out/'front-buffer.log').write_text(front_result.stdout)
print(front_result.stdout,end='')
result={'status':'PASS','cases':13,'source_sha256':hashlib.sha256(path.read_bytes().replace(b'\r\n',b'\n')).hexdigest(),
    'function_sha256':hashlib.sha256(function.encode()).hexdigest(),'gpu_tested':False,
    'android_release_cases':8,'android_function_sha256':hashlib.sha256(android_function.encode()).hexdigest(),
    'front_buffer_cases':8,'front_function_sha256':hashlib.sha256(front_function.encode()).hexdigest(),
    'scope':'No export after materialization errors; unsupported ioctl safely falls back; zero-wait releases follow queue order; failures propagate.'}
(out/'validation.json').write_text(json.dumps(result,indent=2)+'\n')
