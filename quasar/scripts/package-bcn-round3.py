"""Package the exact tested BC4 runtime, with source and research evidence."""
from pathlib import Path
import hashlib
import json
import re
import shutil
import subprocess
import sys
import zipfile

root = Path(__file__).resolve().parents[2]
work = root / 'quasar/build-bcn-round3-20261017'
research = root / 'artifacts/bcn-round3-20261017'
out = root / 'packages/quasar940-adrenotools/quasar4-bcn-r3-experimental-20261017'
prior = root / 'packages/quasar940-adrenotools/quasar4-v045-20261017'
profile_path = root / 'quasar/radv-integration/vendored-mesa-bcn-round3-20261017/source.json'
llvm = Path('C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin')
read = lambda path: json.loads(path.read_text(encoding='utf-8-sig'))
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
driver = work / 'vulkan.quasar.so'
driver_sha = sha(driver)
profile, build = read(profile_path), read(work / 'driver/quasar-radv-build-manifest.json')
validation = read(work / 'validation.json')
controls = read(research / 'runtime-controls01/results.json')
summary = read(research / 'summary.json')
loops = read(research / 'loop-validation.json')

if validation['driver_sha256'] != driver_sha or controls['drivers']['candidate'] != driver_sha:
    raise RuntimeError('Controls do not match the packaged library')
if validation['source_profile_sha256'] != sha(profile_path) or build['sourceProfileSha256'] != sha(profile_path):
    raise RuntimeError('Build source profile differs')
if sha(Path(build['artifact'])) != build['artifactSha256'].lower():
    raise RuntimeError('Unstripped build changed')
if validation['default_pass_processes'] != 80 or not validation['fault_counters_stable']:
    raise RuntimeError('Focused runtime validation failed')
if sha(research / 'runtime-controls01/results.json') != validation['controls_sha256']:
    raise RuntimeError('Runtime control data changed')
for run in controls['runs']:
    log = research / 'runtime-controls01' / run.get('log_name', run['name'] + '.log')
    if sha(log) != run['log_sha256']:
        raise RuntimeError('Runtime control log changed: ' + run['name'])
if loops['status'] != 'VALIDATED_PROTOTYPE_ONLY' or summary['oracle_captures'] != 72:
    raise RuntimeError('Research evidence is incomplete')

header = subprocess.check_output([str(llvm / 'llvm-readelf.exe'), '-h', str(driver)], text=True)
dynamic = subprocess.check_output([str(llvm / 'llvm-readelf.exe'), '-d', str(driver)], text=True)
notes = subprocess.check_output([str(llvm / 'llvm-readelf.exe'), '-n', str(driver)], text=True)
needed = re.findall(r'\(NEEDED\).*?\[(.*?)\]', dynamic)
expected = {'libhardware.so', 'liblog.so', 'libnativewindow.so', 'libsync.so', 'libm.so', 'libdl.so', 'libc.so'}
if not re.search(r'Machine:\s+AArch64', header) or not re.search(r'Type:\s+DYN', header) or set(needed) != expected:
    raise RuntimeError('ELF architecture or dependencies differ')
elf_build_id = re.search(r'Build ID:\s+([0-9a-f]+)', notes)
if not elf_build_id or profile['radv_build_id_override'].encode() not in driver.read_bytes() or profile['pipeline_cache_abi'].encode() not in driver.read_bytes():
    raise RuntimeError('Build ID or cache ABI differs')
if out.exists():
    raise RuntimeError('Refusing to replace an existing package directory')
out.mkdir(parents=True)

def write_json(name, data):
    (out / name).write_text(json.dumps(data, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')

meta = read(prior / 'meta.json')
attribution = meta['description'].partition('PVRTC1 decoder/reference attribution:')[2]
if not attribution:
    raise RuntimeError('Required PVRTC attribution is absent')
label = 'Quasar-v0.4.5-BCN-R3-Experimental'
meta.update(name=label, packageVersion=label + '-20261017',
    driverVersion='26.3.0-devel; Quasar 0.4.5 BCN R3 experimental',
    description=('Experimental Xclipse 940 build with the validated BC4 UNORM/SNORM column decode improvement. '
        'Includes the earlier BC4 carrier specialization and optional BC6H lane variants; BC6H defaults remain unchanged. '
        'Preserves the v0.4.5 corrections. 80 focused standard-path processes passed on this exact binary. '
        'The inherited BC4-to-BC3 carrier precision limit remains. Full release regression, CTS and games were not rerun. '
        'New BC7/BC5 ASTC encoders and BC6H split/RGB9E5 representations are laboratory probes, not integrated in this ZIP.\n\n'
        'PVRTC1 decoder/reference attribution:' + attribution))
write_json('meta.json', meta)
write_json('validation.json', validation | {
    'package': label, 'research_gpu_timeout_recorded': True,
    'research_timeout_included_in_runtime_passes': False,
    'research_timeout_dataset': 'bc7-4k-extra01',
    'bc7_astc_probe_integrated': False, 'bcn_split_probe_integrated': False})
shutil.copyfile(driver, out / meta['libraryName'])
shutil.copyfile(profile_path, out / 'source-profile.json')
shutil.copyfile(prior / 'THIRD_PARTY_NOTICES.txt', out / 'THIRD_PARTY_NOTICES.txt')
readme = '''# Quasar 0.4.5 BCN R3 — experimental, Xclipse 940

Importe Quasar-v0.4.5-BCN-R3-Experimental.zip pelo seletor de drivers.
O binário inclui o decode BC4 por colunas, validado no aparelho, e preserva
as correções do 0.4.5. O decode 4K medido levou 9,5–13,1% menos tempo.
Os caminhos padrão passaram em 80 processos de controles focados.

Os novos encoders BC7/BC5 para ASTC, RGB9E5 e leitura split BC6H continuam
em probes de laboratório. Este ZIP não ativa esses caminhos nos jogos.
A economia temporária de aproximadamente 35 MiB do novo probe BC7 não
é uma economia oferecida por este driver. O carrier BC4→BC3 conserva sua
limitação de precisão anterior. BC6H mantém os padrões anteriores.

A pesquisa registrou um timeout num lote longo BC7 4K, separado dos 80
passes do runtime. O harness passou a dividir as submissões; a repetição
e os testes seguintes não aumentaram os contadores da GPU. Consulte o
relatório incluído no arquivo source-evidence para detalhes e limitações.

Jogos, CTS e a matriz completa de regressão não foram reexecutados.
As fontes correspondentes, licenças, perfil e evidências estão no ZIP
source-evidence. O pacote 0.4.5 anterior permanece disponível separadamente.
'''
(out / 'README.md').write_text(readme, encoding='utf-8')

def archive(destination, entries):
    with zipfile.ZipFile(destination, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for name, path in sorted(entries.items()):
            info = zipfile.ZipInfo(name, (2026, 10, 17, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            z.writestr(info, path.read_bytes())
    with zipfile.ZipFile(destination) as z:
        if z.testzip():
            raise RuntimeError('ZIP CRC validation failed')

driver_zip = out / (label + '.zip')
archive(driver_zip, {name: out / name for name in [
    'meta.json', 'vulkan.quasar.so', 'THIRD_PARTY_NOTICES.txt', 'validation.json']})
with zipfile.ZipFile(driver_zip) as z:
    if hashlib.sha256(z.read(meta['libraryName'])).hexdigest() != driver_sha:
        raise RuntimeError('ZIP library differs from the tested binary')
print('EXPERIMENTAL_DRIVER_ZIP_VERIFIED', driver_zip, flush=True)

entries = {}
for name, digest in profile['repository_inputs_sha256'].items():
    path = root / name
    data = path.read_bytes()
    if b'\0' not in data:
        data = data.replace(b'\r\n', b'\n')
    if hashlib.sha256(data).hexdigest() != digest:
        raise RuntimeError('Corresponding source changed: ' + name)
    entries['repository/' + name] = path
for name in ['README.md', 'meta.json', 'validation.json', 'source-profile.json', 'THIRD_PARTY_NOTICES.txt']:
    entries[name] = out / name
for path in [root / 'docs/investigations/bcn-round3-20261017.md',
             work / 'driver/quasar-radv-build-manifest.json', work / 'validation.json',
             profile_path, *root.glob('quasar/scripts/*bcn*round3*.py'),
             *root.glob('quasar/scripts/*bc4*round3*.py'),
             *research.glob('*.json'), *research.glob('*/quality-summary.json'),
             *research.glob('shader-stats*/*.json'), *research.glob('shader-stats*/*.log'),
             *research.glob('runtime-controls01/*.json'), *research.glob('runtime-controls01/*.log'),
             *research.glob('bc7-4k-extra01/*.json')]:
    entries['evidence/' + path.relative_to(root).as_posix()] = path
source_zip = out / (label + '-source-evidence.zip')
archive(source_zip, entries)
write_json('package-validation.json', {
    'status': 'EXPERIMENTAL_PACKAGE_VERIFIED', 'driver_sha256': driver_sha,
    'driver_bytes': driver.stat().st_size, 'source_profile_sha256': sha(profile_path),
    'adrenotools_zip_sha256': sha(driver_zip), 'source_evidence_zip_sha256': sha(source_zip),
    'elf_needed': needed, 'radv_build_id_override': profile['radv_build_id_override'],
    'elf_build_id': elf_build_id[1],
    'source_identity_files': len(profile['repository_inputs_sha256']),
    'corresponding_source_and_evidence_files': len(entries),
    'focused_default_pass_processes': 80, 'games_tested': False,
    'full_release_regression_replayed': False, 'bc7_astc_probe_integrated': False})
print('EXPERIMENTAL_PACKAGE_COMPLETE', driver_zip.stat().st_size,
      sha(driver_zip), source_zip.stat().st_size, flush=True)
