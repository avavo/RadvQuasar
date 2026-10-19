"""Package the focused ASTC8 experiment, preserving the separate release gates."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import zipfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--session', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--downloads', type=Path, required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parents[2]
session, out = args.session.resolve(), args.output.resolve()
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
device = json.loads((session / 'device/results.json').read_bytes())
host = json.loads((session / 'host/results.json').read_bytes())
driver = session / 'vulkan.quasar.so'
profile = root / 'quasar/radv-integration/vendored-mesa-bc7-astc8-20261019/source.json'
assert device['status'] == host['status'] == 'PASS'
assert device['file_sha256']['candidate.so'] == sha(driver)
assert len(device['default_pairs']) == 8 and all(p['status'] == 'A_B_IDENTICAL' for p in device['default_pairs'])
assert len(device['enabled']) == 19 and len(device['queries']) == 6
oracles = [r for r in device['enabled'] if 'arm_oracle' in r]
assert len(oracles) == 17 and all(r['arm_oracle']['wrong_components'] == 0 for r in oracles)
records = [r for p in device['default_pairs'] for r in p['runs']] + device['enabled'] + device['queries']
for r in records:
    assert r['before']['faults'] == r['after']['faults'] == device['initial']['faults']
    assert sha(session / 'device' / (r['name']+'.log')) == r['log_sha256']
assert all(v == 0 for v in device['final']['faults'].values())
for name, digest in host['source_sha256'].items():
    assert sha(root / name) == digest, name
assert sha(root / 'quasar/scripts/run-bc7-astc8-device.py') == device['runner_sha256']
blob = driver.read_bytes()
assert blob[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<HH', blob, 16) == (3,183)
subprocess.run([sys.executable, str(root / 'quasar/scripts/mesa-source.py'), '--profile', str(profile)], check=True)
out.mkdir(parents=True, exist_ok=False)
parent = root / 'packages/quasar940-adrenotools/quasar4-mm-memory-20261018'
meta = json.loads((parent / 'meta.json').read_bytes())
attribution = meta['description'][meta['description'].index('\n\nPVRTC1'):]
name = 'Quasar-BC7-ASTC8-Experimental-20261019'
meta.update(name=name, packageVersion=name,
    driverVersion='26.3.0-devel; Quasar r7 + optional BC7 ASTC 8x8 experiment',
    description='Experimental Quasar build, ASTC8 option disabled by default. '
      'QUASAR_BC7_ASTC_8X8=1 enables lossy BC7 UNORM/sRGB to native ASTC 8x8 on supported Xclipse 940 images. '
      'Original BC7 blocks remain; supports arrays, volumes, mipmaps, mutable views and partial 4x4 updates. '
      'It overrides BC7 mode/alias selectors while active. Default behavior and cache UUID remain unchanged; '
      'enabled mode uses a separate cache UUID. Focused native tests and Arm decoder comparisons pass; '
      'losses against original textures remain, and games/FPS are not validated. '+attribution)
readme = '''QUASAR - BC7 PARA ASTC 8x8 (EXPERIMENTAL)

Este ZIP adiciona uma opcao. Ela vem DESLIGADA por padrao.
Instale este ZIP como driver no app; ZIPs anteriores nao reconhecem a variavel.

PARA ATIVAR
No Winlator, nas variaveis de ambiente do atalho do jogo ou do container:
Nome: QUASAR_BC7_ASTC_8X8
Valor: 1

Em formato de lista:
QUASAR_BC7_ASTC_8X8=1

Encerre completamente o jogo e abra de novo depois de mudar o valor.
Confira atalho e container: um valor pode ser herdado do outro.

PARA DESATIVAR
QUASAR_BC7_ASTC_8X8=0
Sem a variavel, o padrao tambem e 0, salvo propriedade Android herdada.
BC7 volta ao caminho anterior: RGBA8 nos modos 0/1 ou aos seletores do modo 2.

O QUE MUDA QUANDO ESTA LIGADA
- BC7 UNORM e sRGB passam para ASTC 8x8 em imagens 2D/arrays e volumes 3D
  compativeis no Xclipse 940. Imagens 1D mantem o caminho anterior.
- Os blocos BC7 originais continuam guardados. A conversao ocorre no upload
  e nas copias, e nao em cada frame apresentado.
- Tem precedencia sobre a escolha BC7 de QUASAR_BCN_COMPRESSED e sobre
  RADV_XCLIPSE_BC7SRGB_RGBA8. O alias BC7->BC3 nao e usado nesse caminho.
- BC4, BC5 e BC6H mantem suas configuracoes. Nao exige variaveis de logs.
- O modo ativado usa outro UUID de cache. A primeira abertura nesse modo
  pode exigir compilacao de shaders novamente.

MEMORIA MEDIDA POR IMAGEM BC7 4096x4096
Um nivel: original + RGBA8 = 80 MiB; original + ASTC 8x8 = 20 MiB.
Com 13 mipmaps: 106,75 MiB -> 26,75 MiB.
Isso e o requisito da imagem, nao a RAM total do jogo nem o pico de conversao.

QUALIDADE E TESTES
E uma compressao COM PERDAS. Pode reduzir bastante nitidez, cores e alfa em
algumas texturas; o padrao aleatorio teve perdas grandes. Continua opcional.
17 casos GPU conferidos com o decoder independente da Arm, oito pares do
padrao iguais a r7 e seis consultas de cache/memoria no binario final.
Testes sinteticos nao confirmam qualidade em todos os jogos nem ganho de FPS.
Se a imagem ficar ruim, desative com o valor 0 e reabra o jogo.

Build experimental de 19/10/2026. A opcao e destinada ao Xclipse 940.
'''
txt_name = 'Quasar-BC7-ASTC8-LEIA-ME.txt'
(out / txt_name).write_text(readme, encoding='utf-8-sig', newline='\r\n')
notices = (parent / 'THIRD_PARTY_NOTICES.txt').read_text(encoding='utf-8')
if 'Copyright (c) 2026 Lee Gao' not in notices:
    mit = notices[notices.index('Permission is hereby granted'):notices.index('\n---')]
    notices += '\n\nASTC bitstream packer (mesa/src/compiler/glsl/bc_astc_pack.h)\nMIT License\nCopyright (c) 2026 Lee Gao\n\n'+mit+'\n'
(out / 'THIRD_PARTY_NOTICES.txt').write_text(notices, encoding='utf-8')
(out / 'meta.json').write_text(json.dumps(meta, indent=2)+'\n', encoding='utf-8')
validation = {'status': 'PASS', 'experimental': True, 'driver_sha256': sha(driver),
    'default_enabled': False, 'variable': 'QUASAR_BC7_ASTC_8X8', 'default_pairs': 8,
    'enabled_controls': 19, 'arm_oracle_cases': 17, 'queries': 6, 'native_processes': len(records),
    'games_tested': False, 'fps_claim': False, 'quality_losses_retained': True,
    'device_results_sha256': sha(session / 'device/results.json'),
    'host_results_sha256': sha(session / 'host/results.json'), 'source_profile_sha256': sha(profile)}
(out / 'validation.json').write_text(json.dumps(validation, indent=2)+'\n', encoding='utf-8')
shutil.copy2(driver, out / 'vulkan.quasar.so')
shutil.copy2(profile, out / 'source-profile.json')
entries = ['meta.json', 'vulkan.quasar.so', 'THIRD_PARTY_NOTICES.txt', 'validation.json', 'source-profile.json', txt_name]
archive = out / (name+'.zip')
with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as z:
    for entry in entries:
        info = zipfile.ZipInfo(entry, (2026,10,19,0,0,0))
        info.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(info, (out / entry).read_bytes())
with zipfile.ZipFile(archive) as z:
    assert z.testzip() is None and sorted(z.namelist()) == sorted(entries)
    assert hashlib.sha256(z.read('vulkan.quasar.so')).hexdigest() == sha(driver)
    assert json.loads(z.read('meta.json'))['libraryName'] == 'vulkan.quasar.so'
    assert z.read(txt_name) == (out / txt_name).read_bytes()
manifest = {**validation, 'zip_sha256': sha(archive), 'zip_bytes': archive.stat().st_size,
            'txt_sha256': sha(out / txt_name), 'entries': entries}
(out / 'package-validation.json').write_text(json.dumps(manifest, indent=2)+'\n', encoding='utf-8')
for local in [archive, out / txt_name]:
    destination = args.downloads / local.name
    assert not destination.exists(), 'Refusing to replace an existing download'
    shutil.copy2(local, destination)
    assert sha(destination) == sha(local)
print(json.dumps({'status': 'PASS', 'zip': archive.name, 'txt': txt_name,
                  'zip_sha256': sha(archive), 'driver_sha256': sha(driver)}))
