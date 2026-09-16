"""Real Mesa frontend regression runner. Writes fresh evidence, never uses ADB.

Runs compiler/validator/client subprocesses; this is NOT a GPU emulator/test.
"""
import argparse
import hashlib
import json
import re
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--client', type=Path, required=True)
    parser.add_argument('--shader-tools', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--ssbo', action='store_true', help='Expect the new bounded SSBO lowering')
    parser.add_argument('--ssbo-index1', action='store_true', help='Also expect observed index 1 plus 1')
    parser.add_argument('--ssbo-index2', action='store_true', help='Also expect observed index 2 plus 1')
    parser.add_argument('--folding', action='store_true', help='Test upstream constant folding')
    parser.add_argument('--algebraic', action='store_true', help='Test upstream identities')
    parser.add_argument('--export-programs', action='store_true', help='Compare complete emitted files')
    parser.add_argument('--wide-offsets', action='store_true', help='Test exact extended SSBO cases')
    parser.add_argument('--inplace', action='store_true', help='Test observed scalar SSBO[16] += 1')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=False)
    base = '''#version 450
layout(local_size_x=1,local_size_y=1,local_size_z=1) in;
layout(set=0,binding=0,std430) buffer Output { uint words[]; } output_data;
layout(push_constant) uniform Parameters { uint value; } parameters;
void main() { BODY }
'''
    cases = []
    for literal in (1, 2, 64, 65, 66, 0x12345678):
        cases.append((f'add-{literal}', base.replace('BODY',
                      f'output_data.words[16] = parameters.value + {literal}u;'), True, False))
    cases.append(('copy', base.replace('BODY',
                  'uint v = parameters.value; uint w = v; output_data.words[16] = w + 1u;'),
                  True, True))
    standard = base.replace('BODY', 'output_data.words[16] = parameters.value + 1u;')
    for name, source in (
        ('unknown-literal-3', standard.replace('+ 1u', '+ 3u')),
        ('unknown-literal-67', standard.replace('+ 1u', '+ 67u')),
        ('multiply', standard.replace('+ 1u', '* 2u')),
        ('binding-1', standard.replace('binding=0', 'binding=1')),
        ('set-1', standard.replace('set=0', 'set=1')),
        ('output-0', standard.replace('words[16]', 'words[0]')),
        ('local-size-2', standard.replace('local_size_x=1', 'local_size_x=2')),
        ('push-offset-4', standard.replace('uint value;', 'layout(offset=4) uint value;')),
        ('ssbo-read', standard.replace('parameters.value + 1u', 'output_data.words[0] + 1u')),
        ('two-stores', standard.replace(' + 1u;', ' + 1u; output_data.words[17] = parameters.value + 1u;')),
        ('dynamic-index', standard.replace('words[16]', 'words[parameters.value]')),
        ('barrier', standard.replace('void main() {', 'void main() { barrier();')),
        ('branch', standard.replace('void main() {', 'void main() { if (parameters.value == 0u) return;')),
        ('volatile', standard.replace('buffer Output', 'volatile buffer Output')),
    ):
        cases.append((name, source, args.ssbo and name == 'ssbo-read', True))
    if args.ssbo:
        ssbo = standard.replace('parameters.value + 1u', 'output_data.words[0] + 1u')
        cases.extend([
            ('ssbo-add2', ssbo.replace('+ 1u', '+ 2u'), True, True),
            ('ssbo-copy', base.replace('BODY', 'uint v = output_data.words[0]; uint w = v; output_data.words[16] = w + 1u;'), True, True),
            ('ssbo-commuted', ssbo.replace('output_data.words[0] + 1u', '1u + output_data.words[0]'), True, True),
        ])
        for name, source in (
            ('ssbo-index1', ssbo.replace('words[0]', 'words[1]')),
            ('ssbo-index2', ssbo.replace('words[0]', 'words[2]')),
            ('ssbo-index1-add2', ssbo.replace('words[0]', 'words[1]').replace('+ 1u', '+ 2u')),
            ('ssbo-index-dynamic', ssbo.replace('words[0]', 'words[parameters.value]')),
            ('ssbo-add64', ssbo.replace('+ 1u', '+ 64u')),
            ('ssbo-add3', ssbo.replace('+ 1u', '+ 3u')),
            ('ssbo-binding1', ssbo.replace('binding=0', 'binding=1')),
            ('ssbo-set1', ssbo.replace('set=0', 'set=1')),
            ('ssbo-coherent', ssbo.replace('buffer Output', 'coherent buffer Output')),
            ('ssbo-multiple-loads', ssbo.replace('output_data.words[0] + 1u', 'output_data.words[0] + output_data.words[1]')),
        ):
            cases.append((name, source, (args.ssbo_index1 and name == 'ssbo-index1') or
                          (args.ssbo_index2 and name == 'ssbo-index2'), True))
    equivalents = {}
    if args.folding:
        for name, body, reference in (
            ('fold-literal', 'uint a=32u; uint b=34u; output_data.words[16]=parameters.value+(a+b);', 'add-66'),
            ('fold-wrap', 'uint a=0xffffffffu; uint b=2u; output_data.words[16]=parameters.value+(a+b);', 'add-1'),
            ('fold-index1', 'uint a=3u; uint b=2u; output_data.words[16]=output_data.words[a-b]+1u;', 'ssbo-index1'),
        ):
            cases.append((name, base.replace('BODY', body), True, True))
            equivalents[name] = reference
        cases.append(('fold-index2-rejected', base.replace('BODY',
            'uint a=3u; uint b=1u; output_data.words[16]=output_data.words[a-b]+1u;'), args.ssbo_index2, True))
        if args.ssbo_index2:
            equivalents['fold-index2-rejected'] = 'ssbo-index2'  # Retain historic fixture filename.
    if args.ssbo_index2:
        for name, body in (
            ('index3-rejected', 'output_data.words[16]=output_data.words[3]+1u;'),
            ('index2-add2-rejected', 'output_data.words[16]=output_data.words[2]+2u;'),
        ):
            cases.append((name, base.replace('BODY', body), False, True))
    if args.algebraic:
        for name, body, reference in (
            ('identity-mul', 'output_data.words[16]=(parameters.value*1u)+1u;', 'add-1'),
            ('identity-xor', 'output_data.words[16]=(parameters.value^0u)+2u;', 'add-2'),
            ('identity-ssbo', 'uint v=output_data.words[1]; output_data.words[16]=((v+0u)*1u)+1u;', 'ssbo-index1'),
        ):
            cases.append((name, base.replace('BODY', body), True, True))
            equivalents[name] = reference
        cases.append(('live-xor-rejected', base.replace('BODY',
            'output_data.words[16]=(parameters.value^2u)+1u;'), False, True))
    if args.wide_offsets:
        for index in (4, 63, 64, 1023, 1024, 1025):
            cases.append((f'offset-{index}', base.replace('BODY',
                f'output_data.words[16]=output_data.words[{index}]+1u;'), True, True))
        for index in (3, 5, 62, 65, 1022, 1026):
            cases.append((f'offset-reject-{index}', base.replace('BODY',
                f'output_data.words[16]=output_data.words[{index}]+1u;'), False, True))
        for index in (4, 1024, 1025):
            cases.append((f'offset-add2-reject-{index}', base.replace('BODY',
                f'output_data.words[16]=output_data.words[{index}]+2u;'), False, True))
    if args.inplace:
        inplace = base.replace('BODY', 'output_data.words[16]=output_data.words[16]+1u;')
        cases.append(('inplace', inplace, True, True))
        for name, body in (
            ('inplace-copy', 'uint v=output_data.words[16]; output_data.words[16]=v+1u;'),
            ('inplace-fold', 'output_data.words[16]=output_data.words[8u+8u]+(3u-2u);'),
        ):
            cases.append((name, base.replace('BODY', body), True, True))
            equivalents[name] = 'inplace'
        for name, source in (
            ('inplace-add2-reject', inplace.replace('+1u', '+2u')),
            ('inplace-index15-reject', inplace.replace('words[16]', 'words[15]')),
            ('inplace-index17-reject', inplace.replace('words[16]', 'words[17]')),
            ('inplace-volatile-reject', inplace.replace('buffer Output', 'volatile buffer Output')),
            ('inplace-two-stores-reject', inplace.replace('+1u;', '+1u; output_data.words[16]=output_data.words[16]+1u;')),
        ):
            cases.append((name, source, False, True))
    records = []
    checksums = {}

    def run(label, command):
        result = subprocess.run([str(x) for x in command], capture_output=True, timeout=60)
        (args.output / f'{label}.stdout.log').write_bytes(result.stdout)
        (args.output / f'{label}.stderr.log').write_bytes(result.stderr)
        (args.output / f'{label}.command.json').write_text(json.dumps({
            'argv': [str(x) for x in command], 'returncode': result.returncode,
        }, indent=2), encoding='utf-8')
        return result

    for name, source, accepted, nir_only in cases:
        comp = args.output / f'{name}.comp'
        spv = args.output / f'{name}.spv'
        comp.write_text(source, encoding='utf-8')
        compile_result = run(name + '-glslc', [args.shader_tools / 'glslc.exe',
            '--target-env=vulkan1.0', comp, '-o', spv])
        if compile_result.returncode:
            raise RuntimeError(f'{name}: GLSL compilation failed (not a lowering rejection)')
        val = run(name + '-val', [args.shader_tools / 'spirv-val.exe', '--target-env', 'vulkan1.0', spv])
        if val.returncode:
            raise RuntimeError(f'{name}: invalid SPIR-V fixture')
        command = [args.client, spv] + (['--nir-only'] if nir_only else [])
        result = run(name, command)
        output = result.stdout.decode(errors='replace')
        checksum = re.search(r'program_fnv1a64=([0-9a-f]{16})', output)
        if checksum:
            checksums[name] = checksum[1]
        passed = (result.returncode == 0 and 'nir_compile=PASS' in output) if accepted else (
            result.returncode == 1 and 'nir_frontend_rc=0' in output and 'XCLIPSE_NIR_REJECT:' in output)
        records.append({'name': name, 'expected_accept': accepted, 'pass': passed,
                        'returncode': result.returncode, 'spv_sha256': hashlib.sha256(spv.read_bytes()).hexdigest()})
        print(f'{name}: {"PASS" if passed else "FAIL"} rc={result.returncode}', flush=True)
    records.append({'name': 'copy-program-equals-direct', 'pass': bool(checksums.get('copy')) and
                    checksums.get('copy') == checksums.get('add-1')})
    for name, reference in equivalents.items():
        records.append({'name': name+'-program-equivalence', 'pass': bool(checksums.get(name)) and
                        checksums.get(name) == checksums.get(reference)})
    if args.export_programs:
        programs = {}
        for name in sorted(set(equivalents) | set(equivalents.values())):
            binary = args.output / f'{name}.bin'
            result = run(name+'-export', [args.client, args.output / f'{name}.spv', '--emit-program', binary])
            if result.returncode or not binary.is_file():
                raise RuntimeError(f'{name}: program export failed')
            programs[name] = binary.read_bytes()
        for name, reference in equivalents.items():
            records.append({'name': name+'-exact-bytes',
                            'pass': len(programs[name]) == 65536 and programs[name] == programs[reference],
                            'program_sha256': hashlib.sha256(programs[name]).hexdigest()})
        # Exclusive output must preserve existing evidence even on retry.
        if programs:
            name = sorted(programs)[0]
            binary = args.output / f'{name}.bin'
            result = run('exclusive-export', [args.client, args.output / f'{name}.spv', '--emit-program', binary])
            records.append({'name': 'exclusive-export', 'pass': result.returncode == 1 and
                            b'exclusive_output_errno=' in result.stdout and binary.read_bytes() == programs[name]})
    # Malformed framing must fail before Mesa, not be mistaken for a GPU failure.
    malformed = args.output / 'malformed.spv'
    malformed.write_bytes(b'\x03\x02\x23\x07' + b'\x00' * 16)
    result = run('malformed', [args.client, malformed])
    records.append({'name': 'malformed', 'pass': result.returncode == 1 and
                    b'nir_frontend_rc=' in result.stdout, 'returncode': result.returncode})
    manifest = {'gpu_tested': False, 'client_sha256': hashlib.sha256(args.client.read_bytes()).hexdigest(),
                'tests': records, 'passed': sum(r['pass'] for r in records), 'total': len(records)}
    (args.output / 'results.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
    print(f"{manifest['passed']}/{manifest['total']} host checks; GPU not tested")
    return 0 if all(r['pass'] for r in records) else 1


if __name__ == '__main__':
    raise SystemExit(main())
