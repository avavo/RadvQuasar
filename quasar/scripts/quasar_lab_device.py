import os


def default_adb_target():
    return os.environ.get('QUASAR_ADB_SERIAL') or None


def required_adb_target():
    value = default_adb_target()
    if not value:
        raise SystemExit('Set QUASAR_ADB_SERIAL to the intended ADB target')
    return value


def required_device_serial():
    value = os.environ.get('QUASAR_DEVICE_SERIAL')
    if not value:
        raise SystemExit('Set QUASAR_DEVICE_SERIAL to the expected Android hardware serial')
    return value
