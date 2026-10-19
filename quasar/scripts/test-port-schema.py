"""Compare real layout, parser and register-emission bodies with the r6 snapshot."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--baseline', type=Path, required=True)
p.add_argument('--mesa-build', type=Path, required=True)
p.add_argument('--zig', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
a.output.mkdir(parents=True, exist_ok=False)
inputs = {}
def read(name, prior=False):
    data = ((a.baseline if prior else root) / name).read_bytes().replace(b'\r\n', b'\n')
    inputs[('baseline/' if prior else '') + name] = hashlib.sha256(data).hexdigest()
    return data.decode()
def block(text, signature):
    begin = text.index(signature)
    opening = text.index('{', begin)
    depth, end = 1, opening + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[begin:end]

old_gpu = read('mesa/src/amd/common/ac_gpu_info.h', True)
old_key = block(old_gpu, 'struct ac_compiler_info {').replace('struct ac_compiler_info', 'struct prior_compiler_key', 1) + ';'
shader = read('mesa/src/amd/vulkan/radv_shader.h', True)
begin = shader.index('   struct {\n      uint32_t address32_hi;', shader.index('struct radv_compiler_info {'))
end = shader.index('   } hw;', begin)
old_hw = shader[begin:end + 4].replace('   struct {', 'struct prior_hardware_key {', 1) + ';'
old_data = block(read('mesa/src/compiler/nir/nir.h', True), 'struct nir_variable_data {').replace('struct nir_variable_data', 'struct prior_variable_data', 1) + ';'
old_vtn = read('mesa/src/compiler/spirv/vtn_variables.c', True)
begin = old_vtn.index('   case SpvDecorationPerViewNV:', old_vtn.index('apply_var_decoration('))
end = old_vtn.index('   case SpvDecorationNodeMaxPayloadsAMDX:', begin)
prior_rules = 'static void prior_rules(struct test_builder *b, struct prior_variable_data *var_data, const struct test_decoration *dec) { switch (dec->decoration) {\n' + old_vtn[begin:end] + '\ndefault: break; }}'
new_vtn = read('mesa/src/compiler/spirv/vtn_variables.c')
begin = new_vtn.index('   const struct quasar_spirv_io_rule *io =', new_vtn.index('apply_var_decoration('))
end = new_vtn.index('   switch (dec->decoration)', begin)
current_rules = 'static void current_rules(struct test_builder *b, struct nir_variable_data *var_data, const struct test_decoration *dec) {\n' + new_vtn[begin:end] + '\n}'
functions = []
for prior, label in [(True, 'prior'), (False, 'current')]:
    text = read('mesa/src/amd/vulkan/radv_cmd_buffer.c', prior)
    functions.append(block(text, 'static void\nradv_gfx6_emit_fb_color_state(').replace('radv_gfx6_emit_fb_color_state(', label + '_color(', 1))
    meta = read('mesa/src/amd/vulkan/meta/radv_meta.h', prior)
    functions.append(block(meta, 'enum radv_meta_object_key_type {').replace('enum radv_meta_object_key_type', 'enum ' + label + '_meta_key', 1).replace('RADV_META_OBJECT_KEY_', label.upper() + '_META_') + ';')
template = read('quasar/tests/port-schema-host.c.in')
source = template
for key, value in [('OLD_KEY', old_key), ('OLD_HW', old_hw), ('OLD_DATA', old_data), ('PRIOR_RULES', prior_rules), ('CURRENT_RULES', current_rules), ('FUNCTIONS', '\n\n'.join(functions))]:
    source = source.replace('@' + key + '@', value)
generated = a.output / 'schema.c'
generated.write_text(source, encoding='utf-8', newline='\n')
binary = a.output / 'schema.exe'
command = [str(a.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror', '-DHAVE_STRUCT_TIMESPEC', '-DHAVE_FUNC_ATTRIBUTE_UNUSED',
    '-I' + str(root / 'quasar/include'), '-I' + str(root / 'mesa/include'), '-I' + str(root / 'mesa/src'),
    '-I' + str(root / 'mesa/src/compiler/nir'), '-I' + str(root / 'mesa/src/amd/common'),
    '-I' + str(a.mesa_build / 'src'), '-I' + str(a.mesa_build / 'src/compiler'), '-I' + str(a.mesa_build / 'src/compiler/nir'),
    '-I' + str(a.mesa_build / 'src/amd/common'), str(generated), '-o', str(binary)]
r = subprocess.run(command, capture_output=True, text=True)
(a.output / 'build.log').write_text(r.stdout + r.stderr)
if r.returncode: raise RuntimeError(r.stderr)
r = subprocess.run([str(binary)], capture_output=True, text=True)
(a.output / 'run.log').write_text(r.stdout + r.stderr)
if r.returncode: raise RuntimeError(r.stdout + r.stderr)

maps = []
generator = root / 'mesa/src/vulkan/vk_icd_map.py'
for android in [False, True]:
    target = a.output / ('android.map' if android else 'generic.map')
    names = ['mesa/src/vulkan/vulkan-icd-symbols.txt'] + (['mesa/src/vulkan/vulkan-icd-android-symbols.txt'] if android else [])
    subprocess.run([sys.executable, str(generator), *[str(root / name) for name in names], '--output', str(target)], check=True)
    old = read('mesa/src/vulkan/' + ('vulkan-android.sym' if android else 'vulkan.sym'), True)
    old = re.sub(r'#[^\n]*', '', old)
    symbols = lambda text: sorted(re.findall(r'([A-Za-z_]\w*)\s*;', text.split('local:')[0]))
    assert symbols(old) == symbols(target.read_text())
    maps.append({'android': android, 'exports': symbols(target.read_text()), 'status': 'PASS'})
    for name in names: read(name)
for name in ['quasar/include/quasar_shader_contract.h', 'quasar/include/quasar_spirv_io.h',
             'quasar/include/quasar_register_policy.h', 'mesa/src/vulkan/vk_icd_map.py', 'quasar/scripts/test-port-schema.py']:
    read(name)
(a.output / 'summary.json').write_text(json.dumps({'status': 'PASS', 'gpu_work_submitted': False,
    'result': r.stdout.strip(), 'export_maps': maps, 'inputs_lf_sha256': inputs,
    'binary_sha256': hashlib.sha256(binary.read_bytes()).hexdigest(),
    'generated_source_sha256': hashlib.sha256(generated.read_bytes()).hexdigest(),
    'limits': ['The host compares actual types/bodies and register traces with dependency stubs.',
               'Export-map identity does not itself validate the linked library or Android loader.',
               'The SPIR-V decoration callback is extracted; complete SPIR-V parsing and real NIR validation are separate.']}, indent=2) + '\n', encoding='utf-8', newline='\n')
print(r.stdout.strip())
print('generated export maps identical: Android=4, generic=3')
