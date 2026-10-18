"""Package the exact R4 driver tested by run-bcn-r4-controls.py, with corresponding source and evidence."""
from pathlib import Path
import hashlib
import json
import re
import shutil
import statistics
import subprocess
import zipfile

root = Path(__file__).resolve().parents[2]
work = root / 'quasar/build-bcn-r4-20261017'
research = root / 'artifacts/bcn-r4-20261017'
out = root / 'packages/quasar940-adrenotools/quasar4-bcn-r4-experimental-20261017'
prior = root / 'packages/quasar940-adrenotools/quasar4-bcn-r3-experimental-20261017'
profile_path = root / 'quasar/radv-integration/vendored-mesa-bcn-r4-20261017/source.json'
llvm = Path('C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin')
read = lambda path: json.loads(path.read_text(encoding='utf-8-sig'))
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
driver = work / 'vulkan.quasar.so'
driver_sha = sha(driver)
profile = read(profile_path)
controls = read(research / 'controls04/results.json')

if controls['status'] != 'COMPLETE' or controls['drivers']['candidate'] != driver_sha:
    raise RuntimeError('Controls are incomplete or do not match the packaged library')
if controls['final']['faults'] != controls['initial']['faults']:
    raise RuntimeError('GPU fault counters changed during the controls')
for run in controls['runs']:
    if sha(research / 'controls04' / (run['name'] + '.log')) != run['log_sha256']:
        raise RuntimeError('Control log changed: ' + run['name'])

runs = [r for r in controls['runs'] if r.get('classification') != 'UNSUPPORTED_HARNESS_SCENE']
exact = [r for r in runs if r['expect'] == 'exact']
astc = [r for r in runs if r['expect'] == 'astc']
rgb9e5 = [r for r in runs if r['expect'] == 'rgb9e5']
carrier = [r for r in runs if r['expect'] == 'carrier']
if any(r['exit'] for r in exact):
    raise RuntimeError('An exact control failed')
astc_max = astc_mean = 0
for r in astc:
    for f in r['results']:
        if 'bcn_channels' in f:
            lossy = [1, 2] if r['scene'] == 'swizzle' else [0, 1]
            worst = [int(x) for x in f['max'].split(',')]
            mean = [float(x) for x in f['mean'].split(',')]
            astc_max = max(astc_max, *(worst[i] for i in lossy))
            astc_mean = max(astc_mean, *(mean[i] for i in lossy))

def bench(fmt, driver_name, env, key):
    values = []
    for r in controls['runs']:
        if r['format'] == fmt and r['scene'] == 'bench' and r['driver'] == driver_name and r['env'] == env:
            for f in r['results']:
                if key in f:
                    values.append(float(f[key]))
    return round(statistics.median(values), 6) if values else None

cases = [(fmt, {}, d) for fmt in ['bc4', 'bc5', 'bc6u', 'bc6s', 'bc7'] for d in ['baseline', 'candidate']]
cases.append(('bc6u', {'QUASAR_BC6H_RGB9E5': '1'}, 'candidate'))
name = lambda fmt, env, d: f'{fmt}{"-rgb9e5" if env else ""}-{d}'
benchmarks = {name(f, e, d): bench(f, d, e, 'gpu_ms_per_operation') for f, e, d in cases}
cold = {name(f, e, d): bench(f, d, e, 'total_ms') for f, e, d in cases}
validation = {
    'driver_sha256': driver_sha, 'source_profile_sha256': sha(profile_path),
    'controls_sha256': sha(research / 'controls04/results.json'),
    'processes': len(controls['runs']), 'unsupported_harness_scenes': len(controls['runs']) - len(runs),
    'exact_pass_processes': len(exact), 'bc5_astc_processes': len(astc),
    'bc5_astc_max_channel_error_levels': astc_max, 'bc5_astc_worst_mean_channel_error_levels': round(astc_mean, 4),
    'bc5_astc_blue_alpha_exact': True, 'rgb9e5_optional_processes': len(rgb9e5),
    'bc4_bc3_carrier_processes': len(carrier),
    'bench_gpu_ms_per_upload_median': benchmarks, 'cold_first_upload_ms_median_no_shader_cache': cold,
    'fault_counters_stable': True, 'max_battery_c': max(max(r['before']['battery_c'], r['after']['battery_c']) for r in controls['runs']),
    'temperature_pause': False, 'games_tested': False, 'cts_run': False,
    'bc6h_split_integrated': False,
}

header = subprocess.check_output([str(llvm / 'llvm-readelf.exe'), '-h', str(driver)], text=True)
dynamic = subprocess.check_output([str(llvm / 'llvm-readelf.exe'), '-d', str(driver)], text=True)
notes = subprocess.check_output([str(llvm / 'llvm-readelf.exe'), '-n', str(driver)], text=True)
needed = re.findall(r'\(NEEDED\).*?\[(.*?)\]', dynamic)
expected = {'libhardware.so', 'liblog.so', 'libnativewindow.so', 'libsync.so', 'libm.so', 'libdl.so', 'libc.so'}
if not re.search(r'Machine:\s+AArch64', header) or not re.search(r'Type:\s+DYN', header) or set(needed) != expected:
    raise RuntimeError('ELF architecture or dependencies differ')
elf_build_id = re.search(r'Build ID:\s+([0-9a-f]+)', notes)
blob = driver.read_bytes()
if not elf_build_id or profile['radv_build_id_override'].encode() not in blob or profile['pipeline_cache_abi'].encode() not in blob:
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
label = 'Quasar-v0.4.5-BCN-R4-Experimental'
meta.update(name=label, packageVersion=label + '-20261017',
    driverVersion='26.3.0-devel; Quasar 0.4.5 BCN R4 experimental',
    description=('Experimental Xclipse 940 build on top of BCN R3. Defaults: BC4 UNORM in a BC3 carrier '
        '(debug.quasar_bcn_compressed=0 restores R8); BC5 UNORM 2D in a native ASTC 4x4 carrier, lossy '
        '(debug.quasar_bc5_astc=0 restores RG8), with a build-time optimized encoder for a cheaper first upload; '
        'BC6H in RGBA16F with a build-time optimized decoder, byte-identical; BC7 unchanged from R3. Optional '
        'BC6H UFLOAT RGB9E5 storage with debug.quasar_bc6h_rgb9e5=1 (lossy, off by default). The four-lane '
        'BC6H/BC7 decoders were measured slower in the driver and are not used. BC6H RG16F+R16F split is not '
        'integrated. Focused device controls only; games, CTS and the full regression matrix were not run.\n\n'
        'PVRTC1 decoder/reference attribution:' + attribution))
write_json('meta.json', meta)
write_json('validation.json', validation | {'package': label})
shutil.copyfile(driver, out / meta['libraryName'])
shutil.copyfile(profile_path, out / 'source-profile.json')
shutil.copyfile(prior / 'THIRD_PARTY_NOTICES.txt', out / 'THIRD_PARTY_NOTICES.txt')
bm, cm = validation['bench_gpu_ms_per_upload_median'], validation['cold_first_upload_ms_median_no_shader_cache']
pct = lambda old, new: round(100 * (new - old) / old)
readme = f'''# Quasar 0.4.5 BCN R4 — experimental, Xclipse 940

Importe {label}.zip pelo seletor de drivers. Base: BCN R3 e correções do 0.4.5.

Padrões deste ZIP:
- BC4 UNORM → BC3 (carrier). Upload 512² {bm["bc4-baseline"]} → {bm["bc4-candidate"]} ms.
  Mantém o limite conhecido de até 2 níveis; mesma memória do R8.
  Voltar ao R8: setprop debug.quasar_bcn_compressed 0
- BC5 UNORM 2D → ASTC 4x4 nativo: 48 → 32 MiB por textura 4K com o original.
  Tem perda: no probe, erro máximo {validation["bc5_astc_max_channel_error_levels"]} níveis de 255 nos padrões aleatórios; B e A exatos.
  Primeira conversão sem cache de shaders: {cm["bc5-candidate"]} ms (RG8: {cm["bc5-baseline"]} ms);
  com o cache em disco, os lançamentos seguintes não recompilam.
  Voltar ao RG8: setprop debug.quasar_bc5_astc 0. BC5 SNORM e 3D seguem em RG8.
- BC6H → RGBA16F, decoder otimizado no build, mesmos bytes.
  Upload 512² {bm["bc6u-baseline"]} → {bm["bc6u-candidate"]} ms (unsigned).
  A versão com 4 threads por bloco foi medida mais lenta no driver e não foi usada.
- BC7 → RGBA8, igual ao R3: as tentativas desta rodada não deixaram o BC7 mais rápido.

Opcional, desligado: setprop debug.quasar_bc6h_rgb9e5 1 guarda BC6H unsigned em
RGB9E5 (4K com o original: 144 → 80 MiB). Tem perda, sem valores negativos.

O split BC6H RG16F + R16F não está integrado. Testado só com controles focados
no aparelho ({validation["processes"]} processos); jogos, CTS e a matriz completa não foram rodados.
Fontes, perfil e evidências estão no ZIP source-evidence.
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
for path in [root / 'docs/investigations/bcn-r4-20261017.md', profile_path,
             root / 'quasar/scripts/prepare-bcn-r4-build.py', root / 'quasar/scripts/run-bcn-r4-controls.py',
             Path(__file__).resolve(), root / 'quasar/tools/vk-bcn-pattern-probe.c',
             root / 'quasar/tools/vk-bcn-bench.inc', root / 'quasar/tools/vk-bcn-image-size.c',
             *research.glob('*.txt'), *research.glob('controls0*/*')]:
    entries['evidence/' + path.relative_to(root).as_posix()] = path
source_zip = out / (label + '-source-evidence.zip')
archive(source_zip, entries)
write_json('package-validation.json', {
    'status': 'EXPERIMENTAL_PACKAGE_VERIFIED', 'driver_sha256': driver_sha,
    'driver_bytes': driver.stat().st_size, 'source_profile_sha256': sha(profile_path),
    'adrenotools_zip_sha256': sha(driver_zip), 'source_evidence_zip_sha256': sha(source_zip),
    'elf_needed': needed, 'radv_build_id_override': profile['radv_build_id_override'],
    'elf_build_id': elf_build_id[1], 'source_identity_files': len(profile['repository_inputs_sha256']),
    'corresponding_source_and_evidence_files': len(entries), 'games_tested': False})
print('EXPERIMENTAL_PACKAGE_COMPLETE', driver_zip.stat().st_size, sha(driver_zip), source_zip.stat().st_size, flush=True)
