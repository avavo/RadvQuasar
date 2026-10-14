"""Prepare CPU diagnostic guard and verified platform-library reuse over throughput3.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT
"""
import argparse
import difflib
import hashlib
import importlib.util
import json
from pathlib import Path

MODULE = Path(__file__).resolve().parents[1]
PROFILE = MODULE / 'radv-integration/magellan-quasar4-throughput4'
PARENT = MODULE / 'radv-integration/magellan-quasar4-throughput3/profile.json'
DELTA = '../magellan-quasar4-throughput4/0007-cpu-trace-guard-platform-adpf-reuse.patch'
CHANGED = {'src/amd/vulkan/radv_cmd_buffer.c', 'src/vulkan/runtime/vk_android_performance_loader.h',
           'src/vulkan/runtime/vk_xclipse_adpf.c'}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('--verify-only', action='store_true')
    args = parser.parse_args()
    source = args.source.resolve()
    parent = json.loads(PARENT.read_text(encoding='utf8'))
    spec = importlib.util.spec_from_file_location('replay', MODULE / 'scripts/verify-mesa-series.py')
    replay = importlib.util.module_from_spec(spec); spec.loader.exec_module(replay)
    replay.SERIES = parent['series'][:]
    patch_root = MODULE / 'radv-integration/mesa-26.3-devel'
    PROFILE.mkdir(parents=True, exist_ok=True)
    for name, expected in parent['patch_sha256'].items():
        if hashlib.sha256((patch_root / name).read_bytes()).hexdigest() != expected:
            raise ValueError('Changed parent patch: ' + name)
    if not args.verify_only:
        replay.verify(source)
        changes = {
            'src/amd/vulkan/radv_cmd_buffer.c': [
                ('   const bool __p65_diag = pdev->info.xclipse_model == AC_XCLIPSE_940;',
                 '   const bool __p65_diag = pdev->info.xclipse_model == AC_XCLIPSE_940 &&\n'
                 '                           __builtin_expect(ac_xclipse_log_level() >= 2, 0);'),
            ],
            'src/vulkan/runtime/vk_xclipse_adpf.c': [
                ('   void *lib = vk_android_performance_open(&adpf_dependency);',
                 '   const char *loader_reason = NULL;\n'
                 '   void *lib = vk_android_performance_open_with_reason(&adpf_dependency, &loader_reason);'),
                ('      adpf_log("unavailable: native Android performance library/dependency not loadable");',
                 '      adpf_log("unavailable: %s", loader_reason ? loader_reason : "Android performance loader failed");'),
            ],
        }
        delta = ''
        for name in sorted(CHANGED):
            path = source / name; before = path.read_text(encoding='utf8'); after = before
            if name.endswith('vk_android_performance_loader.h'):
                after = (PROFILE / 'vk_android_performance_loader.h').read_text(encoding='utf8')
            else:
                for old, new in changes[name]:
                    if after.count(old) != 1: raise ValueError('Unexpected parent code: ' + name)
                    after = after.replace(old, new, 1)
            delta += f'diff --git a/{name} b/{name}\n'
            delta += ''.join(difflib.unified_diff(before.splitlines(True), after.splitlines(True), fromfile='a/'+name, tofile='b/'+name))
            path.write_text(after, encoding='utf8', newline='\n')
        (patch_root / DELTA).write_text(delta, encoding='utf8', newline='\n')
    replay.SERIES.append(DELTA)
    result = replay.verify(source)
    for name, expected in parent['files_lf_sha256'].items():
        if name not in CHANGED and result['files_lf_sha256'][name] != expected:
            raise ValueError('Unexpected code change: ' + name)
    result.update({'profile': 'quasar4-throughput4-cpu-trace-guard', 'experimental_abi_version': 1,
        'parent_profile_sha256': hashlib.sha256(PARENT.read_bytes()).hexdigest(),
        'changed_files': sorted(CHANGED), 'shader_inputs_vs_parent': 'identical',
        'command_emission_delta': 'diagnostic predicate only; packet emission outside guards unchanged',
        'radv_build_id_override': parent['radv_build_id_override'],
        'clock_writes': False, 'game_fps_gain_measured': False})
    (PROFILE / 'profile.json').write_text(json.dumps(result, indent=2)+'\n', encoding='utf8')
    print('quasar4_throughput4_source=PASS patches=%d files=%d' % (len(replay.SERIES), len(result['files_lf_sha256'])))

if __name__ == '__main__': main()
