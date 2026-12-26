"""Inventory every residual line without treating all compatibility code as ABI/data."""
import argparse
from collections import Counter
import difflib
import hashlib
import json
from pathlib import Path
import re
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('source', type=Path)
p.add_argument('provenance', type=Path)
p.add_argument('output', type=Path)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
audit = json.loads(a.provenance.read_text(encoding='utf-8'))
prior = json.loads((root / 'docs/reports/audits/jimvulkan-replacement-20261014/progress.json').read_text(encoding='utf-8'))
scope = {item['file'] for item in prior['files']}
notes = {item['file']: item['disposition'] for item in prior['files']}
notes.update({
 'src/amd/common/ac_gpu_info.c': 'Restam descrição de memória, IDs/aliases de família, seleção de campos e chamadas de adaptação. Overrides de encoding/CLEAR_STATE foram substituídos por política própria.',
 'src/amd/common/ac_descriptors.c': 'A condição restante seleciona o layout real dos descritores. A montagem especial MSAA foi substituída e testada.',
 'src/amd/common/ac_surface.c': 'Atribuição cmask_size=0 permanece, agora sob decisão da política própria; não é um módulo herdado completo.',
 'src/amd/vulkan/radv_cmd_buffer.c': 'Ainda existem condições/emissões PM4 do porte: override de contexto, reuso NGG, estado blend e flush de culling. São código executável de compatibilidade, não meras declarações ABI.',
 'src/amd/vulkan/radv_queue.c': 'Emissões de preamble e reset CP_PERFMON continuam preservadas. São adaptação executável ao hardware; leitura de opções já é própria.',
 'src/amd/vulkan/radv_image.c': 'Permanecem restrição FMASK, seleção de carrier e guarda de metadados em BO linear; código de compatibilidade explícito, não atribuído como invenção nossa.',
 'src/amd/vulkan/radv_image_view.c': 'As duas cópias da montagem especial FMASK foram removidas; chamadas Mesa de reconstrução do descritor permanecem.',
 'src/amd/vulkan/radv_physical_device.c': 'Permanecem anúncios de capacidades, classificação GPU, bus e integração do orçamento do alias. Finalização dos tipos UMA foi substituída por operação própria validada.',
 'src/amd/vulkan/radv_formats.c': 'Limitação de capabilities e seleção de carrier/native formatos foram substituídas por política própria. Restam assinatura da API e chamada de integração do decoder próprio.',
 'src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c': 'Restam integração VA32, normalização VRAM/GTT, marcação de importados e adaptação da reutilização ao pool próprio. Esses trechos executáveis continuam listados.',
 'src/amd/compiler/aco_insert_NOPs.cpp': 'Bloco NSA herdado foi substituído por tabela de decisão própria; nenhum match contextual residual neste arquivo.',
 'src/amd/common/ac_shader_util.c': 'Bloco GLC/DLC herdado foi substituído por consulta à política própria; nenhum match contextual residual neste arquivo.',
})
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
rows = []
files = []
for item in audit['files']:
    name = item['file']
    if name not in scope: continue
    path = a.source / name
    if path.exists(): assert sha(path) == item['current_sha256'], name
    lines = path.read_text(encoding='utf-8').splitlines() if path.exists() else []
    original_name = 'include/android_stub/android/sync.h' if name == 'include/android_stub/sync/sync.h' else name
    base = subprocess.run(['git', '-C', str(a.source), 'show', 'HEAD:' + original_name], capture_output=True)
    upstream = base.stdout.decode('utf-8').splitlines() if base.returncode == 0 else []
    exact_copy = bool(upstream) and [line.rstrip() for line in lines] == [line.rstrip() for line in upstream]
    upstream_lines = {}
    if upstream:
        matcher = difflib.SequenceMatcher(None, [line.strip() for line in upstream],
                                         [line.strip() for line in lines], autojunk=False)
        for block in matcher.get_matching_blocks():
            if sum(bool(line.strip()) for line in lines[block.b:block.b + block.size]) >= 4:
                for offset in range(block.size): upstream_lines[block.b + offset + 1] = block.a + offset + 1
    for match in item['matches']:
        number, text = match['current_line'], match['text']
        assert lines[number - 1].strip() == text.strip(), (name, number)
        if exact_copy or number in upstream_lines:
            category = 'verified_upstream_context'
        elif text.startswith('#') or name.endswith('meson.build'):
            category = 'build_or_preprocessor'
        elif (name.endswith('.h') and name not in ('src/amd/common/ac_cmdbuf.h', 'src/amd/vulkan/radv_descriptors.h')) or name.endswith('.sym') or re.match(r'^(VKAPI_ATTR|radv_QueueSignalReleaseImageANDROID|const VkSemaphore|int \*pNativeFenceFd|VkFormat$|bool$|static int$|radv_xclipse_stages_at\(void\)|radv_bc_emulation_format\(VkFormat)', text.strip()):
            category = 'interface_declaration'
        elif name == 'src/amd/common/ac_cmdbuf.h' and text.strip().startswith('void ac_xclipse_va32_violation'):
            category = 'interface_declaration'
        elif text.strip() in ('break;', 'return;', 'else', 'else {'):
            category = 'common_control_token'
        elif name == 'src/amd/common/amd_family.c':
            category = 'hardware_target_name'
        else:
            category = 'retained_executable_compatibility'
        row = {'file': name, 'line': number, 'text': text, 'category': category,
               'context': lines[max(0, number - 3):number + 2]}
        if exact_copy or number in upstream_lines:
            row.update(upstream_path=original_name, upstream_line=number if exact_copy else upstream_lines[number])
        rows.append(row)
    files.append({'file': name, 'sha256': item['current_sha256'],
                  'remaining_lines': item['retained_import_delta_code_lines'], 'review': notes[name]})
assert len(files) == 66
counts = dict(Counter(row['category'] for row in rows))
assert len(rows) == audit['retained_import_delta_code_lines']
result = {'status': 'REVIEW_COMPLETE', 'files_reviewed': 66, 'matching_lines': len(rows),
          'matching_files': audit['retained_import_delta_files'], 'categories': counts,
          'all_remaining_are_abi_or_data': False, 'zero_jim_certified': False,
          'profile_sha256': audit['profile_sha256'], 'provenance_sha256': sha(a.provenance),
          'method': 'Exact current source hashes; contextual upstream equality; explicit interface/build labels; all other executable lines retained as compatibility rather than assumed data.',
          'limits': ['Textual matches do not establish exclusive authorship.',
                     'No semantic or legal clean-room certification.',
                     'Small executable compatibility adapters still remain explicitly inventoried.'],
          'files': files, 'lines': rows}
a.output.mkdir(parents=True, exist_ok=True)
(a.output / 'residual-lines.json').write_text(json.dumps(result, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
table = ['# Linhas residuais, uma a uma', '',
         'A coluna de código executável não é reduzida a ABI/dados. Coincidência textual também não estabelece autoria exclusiva.', '',
         '| Arquivo:linha | Categoria | Código |', '|---|---|---|']
for row in rows:
    text = row['text'].replace('|', '&#124;').replace('`', '&#96;')
    table.append(f"| {row['file']}:{row['line']} | {row['category']} | `{text}` |")
(a.output / 'residual-lines.md').write_text('\n'.join(table) + '\n', encoding='utf-8')
print(json.dumps({'matching_files': result['matching_files'], 'matching_lines': len(rows), 'categories': counts}))
