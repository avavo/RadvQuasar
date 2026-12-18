"""Package the S24+ RE4 test using the AP binary validated on the phone."""
import hashlib
import json
from pathlib import Path
import zipfile


ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'dist/RADV_QUASAR_v0.4.9AP_A55_BC7_ASTC_TEST.zip'
OUTPUT = ROOT / 'dist/RADV_QUASAR_v0.4.9AR_RE4_TEST.zip'
EXPECTED_BINARY_SHA256 = 'c618d01e5494054516219511a97cf3b8868dacbc0cd71a8ff56cff8b5765d09b'


def digest(data):
    return hashlib.sha256(data).hexdigest()


def main():
    with zipfile.ZipFile(SOURCE) as source:
        if source.testzip() is not None:
            raise ValueError('The AP archive failed its CRC check')
        binary = source.read('vulkan.quasar.so')
        metadata = json.loads(source.read('meta.json'))
    if digest(binary) != EXPECTED_BINARY_SHA256:
        raise ValueError('The AP binary differs from the one tested on the S24+')
    metadata['name'] = 'Quasar RADV v0.4.9AR RE4 Test'
    metadata['packageVersion'] = 'Quasar-v0.4.9AR-RE4-Test'
    metadata['description'] = ('Same driver binary as v0.4.9AP. RE4 startup images tested on '
                               'Xclipse 940 after Banana Native prepared shaders.')
    with zipfile.ZipFile(OUTPUT, 'w') as target:
        for name, data in (('meta.json', (json.dumps(metadata, indent=2) + '\n').encode()),
                           ('vulkan.quasar.so', binary)):
            entry = zipfile.ZipInfo(name, (2026, 12, 16, 0, 0, 0))
            entry.compress_type = zipfile.ZIP_DEFLATED
            entry.external_attr = 0o644 << 16
            target.writestr(entry, data, compresslevel=6)
    with zipfile.ZipFile(OUTPUT) as target:
        assert target.namelist() == ['meta.json', 'vulkan.quasar.so']
        assert target.testzip() is None
        assert digest(target.read('vulkan.quasar.so')) == EXPECTED_BINARY_SHA256
        assert json.loads(target.read('meta.json')) == metadata
    print(json.dumps({'path': str(OUTPUT), 'zip_sha256': digest(OUTPUT.read_bytes()),
                      'driver_sha256': digest(binary), 'binary_changed_from_ap': False}, indent=2))


if __name__ == '__main__':
    main()
