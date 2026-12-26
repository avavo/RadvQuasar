"""Package the exact synthetic-tested BC7 memory candidate without claiming game stability."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import zipfile

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--driver', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--downloads', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
report = root / 'docs/reports/bc7-memory-preference-20261020'
sha = lambda data: hashlib.sha256(data).hexdigest()
build = json.loads((report / 'build.json').read_bytes())
device = json.loads((report / 'device.json').read_bytes())
host = json.loads((report / 'host.json').read_bytes())
profile = root / build['source_profile']
blob = a.driver.read_bytes()
digest = sha(blob)
assert build['status'] == device['status'] == host['status'] == 'PASS'
assert digest == build['stripped']['sha256'] == device['candidate_sha256']
assert build['production_delta'] == ['mesa/src/amd/vulkan/radv_formats.c', 'mesa/src/amd/vulkan/radv_physical_device.c']
assert build['embedded_shaders_unchanged'] == 34 and build['source_inputs'] == 13045
assert not build['rejected_pops_patch_included'] and not build['bc6_astc_carrier_included']
assert sha(profile.read_bytes()) == build['source_profile_sha256']
assert blob[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<HH', blob, 16) == (3, 183)
assert host['result'] == 'bc7_option_conflict=PASS cases=24576 intentional_changes=96 unaffected=24480'
assert len(device['pixel_pairs']) == 17 and all(p['pixels_equal'] for p in device['pixel_pairs'])
assert len(device['records']) == 54
assert device['raw_logs_collected'] is False and device['games_tested'] is False
assert device['game_crash_fix_established'] is False and device['device_8gb_tested'] is False
assert sha((root / 'quasar/scripts/test-bc7-memory-preference-device.py').read_bytes()) == device['runner_sha256']
for record in device['records']:
    assert record['before']['gpu_fault_counters'] == record['after']['gpu_fault_counters']
patterns = [r for r in device['records'] if 'pattern_result' in r]
assert len(patterns) == 34
for i in range(0, 34, 2):
    left, right = patterns[i:i + 2]
    assert left['sampled_pixels_sha256'] == right['sampled_pixels_sha256']
    assert left['exit_code'] == right['exit_code']
    assert all('guard_violations=0 ' in r['pattern_result'] for r in [left, right])
subprocess.run([sys.executable, str(root / 'quasar/scripts/mesa-source.py'), '--profile', str(profile)], check=True)
out = a.output.resolve()
name = 'Quasar-BC7-Memoria-Candidato-20261020'
txt_name = name + '-LEIA-ME.txt'
assert not out.exists() and a.downloads.is_dir()
for filename in [name + '.zip', txt_name]:
    assert not (a.downloads / filename).exists(), 'Refusing to replace an existing download'
out.mkdir(parents=True)
parent = root / 'packages/quasar940-adrenotools/quasar4-astc-opt-20261019'
meta = json.loads((parent / 'meta.json').read_bytes())
attribution = meta['description'][meta['description'].index('\n\nPVRTC1'):]
meta.update(name=name, packageVersion=name,
    driverVersion='26.3.0-devel; Quasar BC7 memory preference 20261020',
    description='Experimental Xclipse 940 candidate. With compressed mode 2 and BC7 alias enabled, '
      'the alias BC3 preference wins over a simultaneous BC7 ASTC8 request, restoring r2-sized '
      'compatible images. Other defaults and embedded texture shaders are unchanged. '
      '17 paired pixel comparisons and 54 synthetic native processes passed their scoped criteria. '
      'Game exits, long sessions and 8 GB devices remain unverified. No game logs collected. '
      'Rejected POPS patch excluded; no new pageable memory, progress marker or BC6H ASTC HDR support.' + attribution)
text = '''QUASAR - CANDIDATO DE MEMORIA BC7 - 20/10/2026

Instale o ZIP como driver personalizado no Winlator/launcher compativel.
Selecione este driver no atalho/container e encerre/reabra o jogo.
Destino: Xclipse 940 / Exynos 2400, Android API 34 ou superior.

O QUE FOI CORRIGIDO
Nos ZIPs ASTC8/otimizado anteriores, estas tres opcoes juntas escolhiam ASTC8:
QUASAR_BCN_COMPRESSED=2
RADV_XCLIPSE_BC7_ALIAS=1
QUASAR_BC7_ASTC_8X8=1

Agora essa combinacao prefere BC3 com alias, como a 0.4.6 r2 fazia.
BC7 4096x4096 compativel volta de 20 para 16 MiB; com 13 mipmaps,
de 26,75 para 21,375 MiB. Isso nao e a RAM total do jogo nem seu pico.
Layouts inelegiveis para alias ainda podem manter duas representacoes.
O alias BC3 tem perdas e altera os blocos crus devolvidos por leitura CPU.

PARA PEDIR A ECONOMIA DO ALIAS BC3
QUASAR_BCN_COMPRESSED=2
RADV_XCLIPSE_BC7_ALIAS=1
QUASAR_BC7_ASTC_8X8=0

O valor 0 deixa a intencao explicita; o trio com valor 1 tambem prefere alias
neste ZIP. Confira valores herdados do container e do atalho.

PARA USAR ASTC 8x8
QUASAR_BC7_ASTC_8X8=1
RADV_XCLIPSE_BC7_ALIAS=0

ASTC8 continua opcional, desligado por padrao e com perdas.
Nao exige QUASAR_BCN_COMPRESSED=2: o padrao 1 pode ser mantido.
O modo 2 tambem afeta BC4/BC5 SNORM; os seletores anteriores permanecem.
BC5 UNORM continua ASTC4x4 por padrao; BC6H continua RGBA16F.
QUASAR_BC6H_RGB9E5=1 segue opcional para BC6H unsigned, com perda de precisao.
BC6H signed permanece RGBA16F. BC6H ASTC HDR NAO esta neste driver.

TESTES E LIMITES
24.576 selecoes no host; 17 pares de imagem com bytes identicos ao caminho
de referencia; 54 processos sinteticos no aparelho. As perdas anteriores
de qualidade permanecem: igualdade pareada nao significa imagem exata.
Uploads repetidos ficaram com memoria residual constante, sem novas falhas
GPU na validacao final. Testado no SM-S926B; dispositivo de 8 GB nao testado.
O alias BC3 economiza memoria residente, mas teve maior HWM de processo na
preparacao fria que ASTC8. A regra nao elimina todos os picos de memoria.

Os fechamentos de RE4 Remake, RE8, RE9 e outros jogos NAO estao comprovadamente
resolvidos por estes testes. Este e um candidato com uma correcao de selecao
de memoria demonstrada, sem promessa de estabilidade total ou ganho de FPS.

EXTENSOES E BC6H
Interlock continua desligada por padrao: a tentativa de correcao falhou
e foi descartada. Pageable memory exige suporte funcional ainda pendente.
VK_EXT_progress_marker nao consta no registro Khronos consultado;
VK_AMD_buffer_marker ja existe. Nenhum suporte ficticio foi anunciado.
O encoder BC6H ASTC HDR melhorou nos testes isolados, mas a amostragem nativa
continua falhando e nao foi integrada aos jogos.

Nao sao necessarias variaveis de logs. Nao foram coletados logs dos jogos.
Controles termicos Android/kernel nao foram alterados.

Biblioteca SHA-256:
''' + digest + '\n'
(out / txt_name).write_text(text, encoding='utf-8-sig', newline='\r\n')
(out / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n', encoding='utf-8', newline='\n')
(out / 'vulkan.quasar.so').write_bytes(blob)
shutil.copy2(parent / 'THIRD_PARTY_NOTICES.txt', out / 'THIRD_PARTY_NOTICES.txt')
assert 'Copyright (c) 2026 Lee Gao' in (out / 'THIRD_PARTY_NOTICES.txt').read_text(encoding='utf-8')
shutil.copy2(profile, out / 'source-profile.json')
validation = {'status': 'PASS', 'experimental': True, 'validation_scope': device['validation_scope'],
    'driver_sha256': digest, 'source_profile_sha256': sha(profile.read_bytes()),
    'host_cases': 24576, 'pixel_pairs': 17, 'native_processes': 54,
    'gpu_tested': True, 'games_tested': False, 'game_crash_fix_established': False,
    'device_8gb_tested': False, 'raw_logs_collected': False,
    'default_changed': False, 'bc6_astc_carrier_included': False, 'rejected_pops_patch_included': False,
    'build_validation_sha256': sha((report / 'build.json').read_bytes()),
    'device_validation_sha256': sha((report / 'device.json').read_bytes()),
    'host_validation_sha256': sha((report / 'host.json').read_bytes()),
    'packager_sha256': sha(Path(__file__).read_bytes())}
(out / 'validation.json').write_text(json.dumps(validation, indent=2) + '\n', encoding='utf-8')
for src, dest in [('build.json', 'build-validation.json'), ('host.json', 'host-validation.json'), ('device.json', 'device-validation.json')]:
    shutil.copy2(report / src, out / dest)
entries = sorted(path.name for path in out.iterdir())
archive = out / (name + '.zip')
with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as z:
    for entry in entries:
        info = zipfile.ZipInfo(entry, (2026, 10, 20, 0, 0, 0))
        info.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(info, (out / entry).read_bytes())
with zipfile.ZipFile(archive) as z:
    assert z.testzip() is None and sorted(z.namelist()) == entries
    for entry in entries:
        assert z.read(entry) == (out / entry).read_bytes()
manifest = {**validation, 'zip': archive.name, 'zip_sha256': sha(archive.read_bytes()),
    'zip_bytes': archive.stat().st_size, 'txt': txt_name, 'txt_sha256': sha((out / txt_name).read_bytes()),
    'entries_sha256': {name: sha((out / name).read_bytes()) for name in entries}}
(out / 'package-validation.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
for path in [archive, out / txt_name]:
    shutil.copy2(path, a.downloads / path.name)
    assert sha((a.downloads / path.name).read_bytes()) == sha(path.read_bytes())
print(json.dumps({'status': 'PASS', 'zip': archive.name, 'zip_bytes': manifest['zip_bytes'],
                  'zip_sha256': manifest['zip_sha256'], 'driver_sha256': digest, 'games_tested': False}))
