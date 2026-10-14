import collections
import json
from pathlib import Path
import re

repo=Path(__file__).resolve().parents[2]
original=json.loads((repo/'data/devices/SM-S926B/2026-10-13-fauxvktest-throughput4/analysis.json').read_text())
rows=[]
for row in original['listed_formats_without_optimal_sampling']:
    name=row['name']
    if re.fullmatch(r'VK_FORMAT_(R8G8B8|B8G8R8|R16G16B16|R32G32B32)_(UNORM|SNORM|UINT|SINT|SFLOAT|SRGB)',name):
        category='RGB_BACKING_IMPLEMENTED_GPU_PENDING'
    elif '_USCALED' in name or '_SSCALED' in name:
        category='SCALED_FORMAT_NO_IMAGE_SAMPLING_IMPLEMENTATION'
    elif '64' in name:
        category='64BIT_FORMAT_NO_IMAGE_SAMPLING_IMPLEMENTATION'
    elif 'D24' in name:
        category='D24_DISABLED_IN_UPSTREAM_BASE'
    else:category='OTHER_UNSUPPORTED_IMAGE_FORMAT'
    rows.append({**row,'compat6_category':category,'gpu_pass_inferred':False})
unimplemented={name:'Still unsupported in this build; no replacement backend has been implemented.'
    for name in original['unsupported_features']}
result={'status':'SOURCE_COVERAGE_NOT_GPU_CERTIFICATION',
    'format_categories':dict(collections.Counter(r['compat6_category'] for r in rows)),
    'original_formats_without_optimal_sampling':rows,
    'original_format_execution_failures':original['format_execution_failures_in_supplied_json'],
    'original_untested_feature_bits':original['untested_features'],
    'unchanged_unsupported_features':unimplemented,
    'added_backend_candidates':['VK_EXT_mesh_shader (mesh/task path with indirect-count guard)',
        'VK_IMG_format_pvrtc (four PVRTC1 formats; PVRTC2 unavailable)',
        'VK_KHR_shared_presentable_image (Android loader, conditional front-buffer capability)'],
    'dx12_ultimate_certified':False,'new_binary_fps_measured':False,
    'warning':'Do not turn untested into pass, or format capability flags into execution failures.'}
out=repo/'quasar/radv-integration/magellan-quasar4-compat6/coverage.json'
out.write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({'format_categories':result['format_categories'],'remaining_unsupported_features':len(unimplemented),
    'new_binary_fps_measured':False}))
