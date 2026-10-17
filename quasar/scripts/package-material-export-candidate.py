"""Stage a material diagnostic rebuild; this does not create a validated release."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import zipfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--build', type=Path, required=True)
parser.add_argument('--strip', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--variant', choices=['export-vm', 'native-astc'], default='export-vm')
args = parser.parse_args()
root = Path(__file__).resolve().parents[2]
revision = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=root, text=True).strip()
if revision != 'd2a401eb50c181e3b8d5b6018cf65aa6b61f3f73':
    raise SystemExit('This diagnostic package names the d2a401e source revision')
manifest = json.loads((args.build / 'quasar-radv-build-manifest.json').read_text(encoding='utf-8-sig'))
source = Path(manifest['artifact'])
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
if sha(source) != manifest['artifactSha256'].lower() or not manifest['xclipse940ProfileCompiled']:
    raise SystemExit('Build artifact differs from its manifest or lacks the Xclipse profile')
if args.output.exists():
    raise SystemExit('Choose a fresh candidate directory')
args.output.mkdir(parents=True)
driver = args.output / 'vulkan.quasar.so'
shutil.copyfile(source, driver)
subprocess.run([str(args.strip), '--strip-unneeded', str(driver)], check=True)
data = driver.read_bytes()
markers = ['RADV_XCLIPSE_EXP_VM', 'quasar940-exp-vm-default-v1']
if args.variant == 'native-astc':
    markers += ['quasar940-native-astc-ldr-v1', 'debug.radv_xclipse_native_astc']
if not all(marker.encode() in data for marker in markers):
    raise SystemExit('Stripped library lacks the export-VM fix')
reference = root / 'packages/quasar940-adrenotools/quasar4-memory-throughput-20261016'
meta = json.loads((reference / 'meta.json').read_bytes())
attribution = meta['description'].partition('\n\nPVRTC1 decoder/reference attribution:')[2]
if not attribution:
    raise SystemExit('Required PVRTC attribution is absent')
meta.update(name='Quasar940-material-expvm-d2a401e-diagnostic',
            packageVersion='Quasar940-material-expvm-d2a401e-diagnostic-20261016',
            driverVersion='26.3.0-devel; export VM d2a401e; diagnostic',
            description='Diagnostic rebuild of d2a401eb5, including the existing Xclipse 940 '
                        'pixel-export valid-mask fix and its cache identity. GPU validation of '
                        'this exact binary is pending. Zelda TOTK, RE2, water, UI corruption and '
                        'cutscene hangs are not certified as fixed.\n\n'
                        'PVRTC1 decoder/reference attribution:' + attribution)
(args.output / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n', encoding='utf-8')
if args.variant == 'native-astc':
    meta.update(name='Quasar940-material-native-astc-diagnostic',
                packageVersion='Quasar940-material-native-astc-diagnostic-20261016',
                driverVersion='26.3.0-devel; export VM + native ASTC LDR opt-in; diagnostic',
                description='Diagnostic source delta over d2a401eb5. Adds all 28 native ASTC LDR '
                            'formats in opt-in mode RADV_XCLIPSE_NATIVE_ASTC=2 or '
                            'debug.radv_xclipse_native_astc=2. Default mode 1 preserves partial '
                            '4x4/8x8 support. Includes the existing pixel-export VM fix. '
                            'GPU and Zelda validation of this exact binary are pending.\n\n'
                            'PVRTC1 decoder/reference attribution:' + attribution)
    (args.output / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n', encoding='utf-8')
shutil.copyfile(reference / 'THIRD_PARTY_NOTICES.txt', args.output / 'THIRD_PARTY_NOTICES.txt')
profile = root / ('quasar/radv-integration/zelda-native-astc-20261016/source.json'
                  if args.variant == 'native-astc' else
                  'quasar/radv-integration/vendored-mesa-memory-throughput-20261016/source.json')
if sha(profile) != manifest['sourceProfileSha256']:
    raise SystemExit('Source profile differs from the completed build')
shutil.copyfile(profile, args.output / 'source-profile.json')
record = {'source_revision': revision, 'variant': args.variant,
          'source_profile_sha256': sha(profile), 'build': manifest,
          'driver_sha256': sha(driver), 'driver_bytes': len(data), 'markers_present': markers,
          'native_validation_passed': False, 'games_tested': False, 'diagnostic_only': True}
if args.variant == 'native-astc':
    record['default_native_astc_mode'] = 1
    record['full_native_astc_mode'] = 2
    record['source_delta'] = json.loads(profile.read_bytes())['parent_delta']
(args.output / 'diagnostic.json').write_text(json.dumps(record, indent=2) + '\n', encoding='utf-8')
archive = args.output / (meta['name'] + '.zip')
with zipfile.ZipFile(archive, 'w', compression=zipfile.ZIP_DEFLATED) as package:
    for name in ['meta.json', 'vulkan.quasar.so', 'THIRD_PARTY_NOTICES.txt', 'diagnostic.json']:
        package.write(args.output / name, name)
with zipfile.ZipFile(archive) as package:
    if hashlib.sha256(package.read('vulkan.quasar.so')).hexdigest() != record['driver_sha256']:
        raise SystemExit('Packaged library differs')
record['zip_sha256'] = sha(archive)
(args.output / 'package-check.json').write_text(json.dumps(record, indent=2) + '\n', encoding='utf-8')
print(json.dumps({'diagnostic_candidate': str(archive.resolve()),
                  'driver_sha256': record['driver_sha256'], 'driver_bytes': len(data),
                  'native_validation_passed': False}))
