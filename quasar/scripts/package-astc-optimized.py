"""Deliver the ASTC optimization as a host-tested experimental candidate, without device validation claims."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import zipfile

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--session', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--downloads', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
session, out = a.session.resolve(), a.output.resolve()
report = root / 'docs/reports/astc-optimization-20261019'
profile = root / 'quasar/radv-integration/vendored-mesa-astc-opt-20261019/source.json'
sha = lambda data: hashlib.sha256(data).hexdigest()
file_sha = lambda path: sha(path.read_bytes())
build = json.loads((report / 'build.json').read_bytes())
host = json.loads((report / 'host.json').read_bytes())
oracle = json.loads((report / 'oracle-control.json').read_bytes())
embedded = json.loads((report / 'embedded-shaders.json').read_bytes())
publication = json.loads((report / 'publication.json').read_bytes())
driver = session / 'vulkan.quasar.so'
assert build['status'] == host['status'] == oracle['status'] == embedded['status'] == 'PASS'
assert build['gpu_tested'] is False and host['gpu_tested'] is False
assert host['adb_used'] is False and build['adb_used'] is False
assert host['parity_blocks'] == {'bc5': 1310720, 'bc7': 65792}
assert embedded['candidate_matches_validated_host_spirv'] is True
assert embedded['changed'] == 4 and embedded['unchanged'] == 30
assert file_sha(driver) == build['stripped']['sha256']
assert file_sha(profile) == build['source_profile_sha256']
for name, expected in publication['files_sha256'].items():
    assert file_sha(root / name) == expected, name
for name, expected in host['source_lf_sha256'].items():
    if not name.startswith('baseline/'):
        assert sha((root / name).read_bytes().replace(b'\r\n', b'\n')) == expected, name
subprocess.run([sys.executable, str(root / 'quasar/scripts/mesa-source.py'), '--profile', str(profile)], check=True)
blob = driver.read_bytes()
assert blob[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<HH', blob, 16) == (3, 183)
source_commit = 'f4d0781008159bd62fc8cdfbd29f9f11c724fba6'
source_profile_path = profile.relative_to(root).as_posix()
committed_profile = subprocess.check_output(['git', 'show', source_commit + ':' + source_profile_path], cwd=root)
assert sha(committed_profile) == file_sha(profile)
assert a.downloads.is_dir() and not out.exists()
name = 'Quasar-ASTC-Otimizado-Experimental-20261019'
txt_name = 'Quasar-ASTC-Otimizado-LEIA-ME.txt'
archive = out / (name + '.zip')
for entry in [archive.name, txt_name]:
    assert not (a.downloads / entry).exists(), 'Refusing to replace an existing download: ' + entry
out.mkdir(parents=True)
parent = root / 'packages/quasar940-adrenotools/quasar4-bc7-astc8-20261019'
meta = json.loads((parent / 'meta.json').read_bytes())
attribution = meta['description'][meta['description'].index('\n\nPVRTC1'):]
meta.update(name=name, packageVersion=name,
    driverVersion='26.3.0-devel; Quasar r9 + ASTC optimization f4d078100',
    description='Experimental Xclipse 940 candidate, validated on the host and in a fresh Android build only. '
      'No device/GPU/ADB tests on this exact library. BC5 UNORM ASTC 4x4 uses indexed palettes; '
      'QUASAR_BC7_ASTC_8X8=1 enables the optional lossy BC7 ASTC 8x8 path, off by default. '
      'Existing output matches the recorded host corpus; CPU timing improvements do not prove GPU/FPS gains. '
      'BC6H ASTC HDR is not included. ' + attribution)
readme = '''QUASAR - ASTC OTIMIZADO (EXPERIMENTAL) - 19/10/2026

Instale o ZIP como driver personalizado no Winlator ou launcher compativel.
Depois selecione este driver no container/atalho e reinicie completamente o jogo.
Destino: Xclipse 940 / Exynos 2400, Android API 34 ou superior.

O QUE ESTA INCLUIDO
- Fonte Quasar f4d078100, incluindo as integracoes anteriores r8/r9.
- BC5 UNORM -> ASTC 4x4 otimizado: paletas e pesos reaproveitados.
- BC7 -> ASTC 8x8 opcional otimizado: endpoints e projecoes reaproveitados.
- BC4, BC6H e caminhos alternativos conservam as configuracoes existentes.
- BC6H -> ASTC HDR NAO esta implementado neste ZIP.

BC5
O caminho ASTC do BC5 UNORM vem ligado por padrao; nao precisa de variavel nova.
Se houver uma configuracao herdada desligando esse caminho, use:
QUASAR_BC5_ASTC=1
Para usar a alternativa decodificada RG8:
QUASAR_BC5_ASTC=0
BC5 SNORM continua no caminho anterior.

BC7 ASTC 8x8 - DESLIGADO POR PADRAO
Para ativar nas variaveis de ambiente do container/atalho:
QUASAR_BC7_ASTC_8X8=1
Para desativar:
QUASAR_BC7_ASTC_8X8=0
Confira container e atalho para evitar valores herdados e reabra o jogo.
O modo ativado tem precedencia sobre os seletores de modo/alias BC7 aplicaveis.
Mantem o original BC7 e usa outro UUID de cache quando ativado.
E uma compressao com perdas, inclusive em detalhes, cores e alfa.

TESTES DESTA BIBLIOTECA
- Build Android fresca: 877 etapas e 13.041 entradas de fonte verificadas.
- 1.310.720 blocos BC5 e 65.792 BC7 identicos ao encoder anterior no host.
- Decoder independente Arm e oito compilacoes SPIR-V validadas.
- Os outros 30 shaders Quasar coincidem com a build anterior r9.
- Tempo de CPU: BC5 36-69% menor; BC7 3-9% menor na maioria dos casos.
  Dois cenarios BC7 ficaram praticamente empatados.
- SEM ADB e SEM testes de aparelho/GPU nesta biblioteca, conforme solicitado.
  Ganho de GPU/FPS e qualidade em jogos ainda nao foram medidos.
As perdas anteriores de compressao permanecem; a representacao e os tamanhos
das imagens nao mudam em relacao ao mesmo modo de compressao anterior.
Nenhuma variavel de logs e necessaria.

FONTE E IDENTIDADE
https://github.com/avavo/Quasar/tree/f4d0781008159bd62fc8cdfbd29f9f11c724fba6
Biblioteca SHA-256:
be9474f98cf080e0bfdc4b9dc2e134dfbf9e9df5d18168c304b9960869a1de7a
Licencas, perfil e evidencia host estao incluidos no ZIP.
'''
(out / txt_name).write_text(readme, encoding='utf-8-sig', newline='\r\n')
(out / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n', encoding='utf-8', newline='\n')
shutil.copy2(parent / 'THIRD_PARTY_NOTICES.txt', out / 'THIRD_PARTY_NOTICES.txt')
assert 'Copyright (c) 2026 Lee Gao' in (out / 'THIRD_PARTY_NOTICES.txt').read_text(encoding='utf-8')
shutil.copy2(driver, out / 'vulkan.quasar.so')
shutil.copy2(profile, out / 'source-profile.json')
for source, destination in [('build.json', 'build-validation.json'), ('host.json', 'host-validation.json'),
    ('oracle-control.json', 'oracle-control.json'), ('embedded-shaders.json', 'embedded-shaders.json')]:
    shutil.copy2(report / source, out / destination)
validation = {'packaging_status': 'PASS', 'experimental': True, 'validation_scope': 'host-and-build-only',
    'driver_source_commit': source_commit, 'driver_sha256': file_sha(driver),
    'gpu_tested': False, 'games_tested': False, 'adb_used': False, 'fps_gain_measured': False,
    'bc5_astc_default': True, 'bc7_astc8_default': False, 'bc7_astc8_variable': 'QUASAR_BC7_ASTC_8X8',
    'bc6h_astc_implemented': False, 'quality_losses_retained': True,
    'source_profile_sha256': file_sha(profile), 'host_validation_sha256': file_sha(report / 'host.json'),
    'build_validation_sha256': file_sha(report / 'build.json'),
    'packager_lf_sha256': sha(Path(__file__).read_bytes().replace(b'\r\n', b'\n'))}
(out / 'validation.json').write_text(json.dumps(validation, indent=2) + '\n', encoding='utf-8', newline='\n')
entries = ['meta.json', 'vulkan.quasar.so', 'THIRD_PARTY_NOTICES.txt', 'source-profile.json',
    'validation.json', 'build-validation.json', 'host-validation.json', 'oracle-control.json',
    'embedded-shaders.json', txt_name]
with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as z:
    for entry in entries:
        info = zipfile.ZipInfo(entry, (2026, 10, 19, 0, 0, 0))
        info.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(info, (out / entry).read_bytes())
with zipfile.ZipFile(archive) as z:
    assert z.testzip() is None and sorted(z.namelist()) == sorted(entries)
    for entry in entries:
        assert z.read(entry) == (out / entry).read_bytes(), entry
    assert json.loads(z.read('meta.json'))['libraryName'] == 'vulkan.quasar.so'
    assert json.loads(z.read('validation.json'))['gpu_tested'] is False
manifest = {**validation, 'zip_sha256': file_sha(archive), 'zip_bytes': archive.stat().st_size,
    'txt_sha256': file_sha(out / txt_name), 'entries_sha256': {n: file_sha(out / n) for n in entries}}
(out / 'package-validation.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8', newline='\n')
for source in [archive, out / txt_name]:
    destination = a.downloads / source.name
    shutil.copy2(source, destination)
    assert file_sha(destination) == file_sha(source)
delivery = {'status': 'PASS', 'destination': 'PC Downloads', 'phone_transfer_attempted': False,
    'zip': archive.name, 'zip_sha256': file_sha(archive), 'zip_bytes': archive.stat().st_size,
    'txt': txt_name, 'txt_sha256': file_sha(out / txt_name), 'driver_sha256': file_sha(driver),
    'gpu_tested': False, 'adb_used': False}
(out / 'delivery.json').write_text(json.dumps(delivery, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps(delivery))
