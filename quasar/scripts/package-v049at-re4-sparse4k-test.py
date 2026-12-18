"""Package the enabled 4 KiB sparse-buffer alignment test for RE4/Xclipse 940."""
import hashlib
import json
from pathlib import Path
import struct
import zipfile


ROOT = Path(__file__).resolve().parents[2]
BINARY = ROOT / 'dist/.quasar-v-bcn-fix-build/src/amd/vulkan/libvulkan_radeon.so'
REFERENCE = ROOT / 'dist/RADV_QUASAR_v0.4.9AR_RE4_TEST.zip'
OUTPUT = ROOT / 'dist/RADV_QUASAR_v0.4.9AT_RE4_SPARSE4K_TEST.zip'


def digest(data):
    return hashlib.sha256(data).hexdigest()


def main():
    binary = BINARY.read_bytes()
    if binary[:4] != b'\x7fELF' or binary[4] != 2 or struct.unpack_from('<H', binary, 18)[0] != 183:
        raise ValueError('Driver must be an AArch64 ELF shared library')
    with zipfile.ZipFile(REFERENCE) as source:
        if source.testzip() is not None:
            raise ValueError('The AR archive failed its CRC check')
        metadata = json.loads(source.read('meta.json'))
    metadata['name'] = 'Quasar RADV v0.4.9AT RE4 Sparse 4K Enabled Test'
    metadata['packageVersion'] = 'Quasar-v0.4.9AT-RE4-Sparse4K-Enabled-Test'
    metadata['description'] = (
        'Experimental Xclipse 940 sparse-buffer alignment test. Uses 4 KiB '
        'sparse-buffer alignment by default on Xclipse 940; set '
        'QUASAR_XCLIPSE_SPARSE_4K=0 to disable. Sparse image granularity and '
        'game shader libraries are unchanged.')
    with zipfile.ZipFile(OUTPUT, 'w') as target:
        for name, data in (
            ('meta.json', (json.dumps(metadata, indent=2) + '\n').encode()),
            ('vulkan.quasar.so', binary),
        ):
            entry = zipfile.ZipInfo(name, (2026, 12, 17, 0, 0, 0))
            entry.compress_type = zipfile.ZIP_DEFLATED
            entry.external_attr = 0o644 << 16
            target.writestr(entry, data, compresslevel=6)
    with zipfile.ZipFile(OUTPUT) as target:
        if target.testzip() is not None or target.namelist() != ['meta.json', 'vulkan.quasar.so']:
            raise ValueError('Packaged archive validation failed')
        if target.read('vulkan.quasar.so') != binary or json.loads(target.read('meta.json')) != metadata:
            raise ValueError('Packaged content differs from candidate')
    print(json.dumps({
        'path': str(OUTPUT),
        'zip_sha256': digest(OUTPUT.read_bytes()),
        'driver_sha256': digest(binary),
        'driver_bytes': len(binary),
        'sparse_4k_default': True,
    }, indent=2))


if __name__ == '__main__':
    main()
