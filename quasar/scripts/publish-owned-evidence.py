"""Publish sanitized audit derivatives while leaving original laboratory records intact."""
import argparse
import hashlib
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
COUNTERS = ('GHG_S', 'GPF_S', 'GTO_S', 'GCF_S', 'GRH_S', 'GRF_S')
IDENTIFIERS = {'serial', 'device_serial', 'android_id'}


def sha(blob):
    return hashlib.sha256(blob).hexdigest()


def identifier_values(value):
    result = set()
    if isinstance(value, dict):
        for key, item in value.items():
            if key.lower() in IDENTIFIERS and isinstance(item, str) and item:
                result.add(item)
            result.update(identifier_values(item))
    elif isinstance(value, list):
        for item in value:
            result.update(identifier_values(item))
    return result


def clean_text(value, redacted):
    for identifier in sorted(redacted, key=len, reverse=True):
        value = value.replace(identifier, '[DEVICE_IDENTIFIER]')
    roots = [str(ROOT.resolve()).replace('\\', '/'), str(ROOT.absolute()).replace('\\', '/'),
             str(Path.home() / 'Documents/ChatGPT/quasar').replace('\\', '/')]
    for root in sorted(set(roots), key=len, reverse=True):
        for spelling in (root, root.replace('/', '\\')):
            value = re.sub(re.escape(spelling), '<WORKSPACE>', value, flags=re.I)
    value = re.sub(r'[A-Za-z]:[/\\]Users[/\\][^/\\\s"<>]+[/\\]AppData[/\\]Local[/\\]Temp', '<TEMP>', value, flags=re.I)
    value = re.sub(r'[A-Za-z]:[/\\]Users[/\\][^/\\\s"<>]+', '<USER_HOME>', value, flags=re.I)
    value = re.sub(r'/data/user/\d+/com\.winlator\.vanilla/files', '<APP_FILES>', value)
    return value


def sanitize(value, redacted, key=''):
    if key.lower() in IDENTIFIERS:
        return '[REDACTED_DEVICE_IDENTIFIER]'
    if isinstance(value, dict):
        return {clean_text(k, redacted): sanitize(v, redacted, k) for k, v in value.items()}
    if isinstance(value, list):
        return [sanitize(item, redacted) for item in value]
    if isinstance(value, str):
        if key in {'counters_before', 'counters_after', 'counters'}:
            counters = {name: int(match.group(1)) for name in COUNTERS
                        if (match := re.search('"' + name + r'":"?(\d+)', value))}
            if counters:
                return counters
        return clean_text(value, redacted)
    return value


def publish(directory, redacted):
    public = directory / 'public'
    public.mkdir(exist_ok=True)
    originals = [path for path in directory.rglob('*.json') if 'public' not in path.relative_to(directory).parts]
    parsed = [(path, path.read_bytes()) for path in sorted(originals)]
    for _, raw in parsed:
        redacted.update(identifier_values(json.loads(raw.decode('utf-8-sig'))))
    entries = []
    for path, raw in parsed:
        relative = path.relative_to(directory)
        clean = sanitize(json.loads(raw.decode('utf-8-sig')), redacted)
        if not isinstance(clean, dict):
            clean = {'reported_data': clean}
        clean['_publication'] = {
            'derivative': True, 'original_local_name': relative.as_posix(), 'original_sha256': sha(raw),
            'hashes_in_report': 'References retain hashes of original local artifacts unless explicitly marked derivative.',
            'sanitization': ['Device identifiers redacted', 'Machine paths replaced by placeholders',
                             'GPU info strings reduced to fault counters where applicable']}
        blob = (json.dumps(clean, ensure_ascii=False, indent=2) + '\n').encode()
        assert not any(identifier in blob.decode() for identifier in redacted)
        destination = public / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_bytes(blob)
        entries.append({'path': relative.as_posix(), 'original_sha256': sha(raw), 'derivative_sha256': sha(blob)})
    logs = []
    for path in sorted(directory.rglob('*.log')):
        if 'public' not in path.relative_to(directory).parts:
            logs.append({'path': path.relative_to(directory).as_posix(), 'sha256': sha(path.read_bytes()),
                         'bytes': path.stat().st_size, 'content_published': False})
    if logs:
        (public / 'log-index.json').write_text(json.dumps({'original_local_logs': logs}, indent=2) + '\n', encoding='utf-8')
    manifest = {'policy': 'Separate public derivatives; raw logs, readbacks and rebuilt binaries remain local.',
                'session': directory.relative_to(ROOT).as_posix(), 'entries': entries}
    (public / 'publication.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    return len(entries)


def public_markdown(path):
    text = path.read_text(encoding='utf-8-sig')
    def replace_link(match):
        label, target = match.groups()
        candidate = target.replace('\\', '/')
        for prefix in ('C:/Users/usuario/Documents/ChatGPT/quasar/', 'C:/Users/usuario/Documents/Quasar/'):
            if candidate.lower().startswith(prefix.lower()):
                candidate = candidate[len(prefix):]
                import os
                candidate = Path(os.path.relpath(ROOT / candidate.split(':')[0], path.parent)).as_posix()
                break
        if re.match(r'^[A-Za-z]:/', candidate):
            marker = '/src/' if '/src/' in candidate else '/include/'
            relative = candidate.split(marker, 1)[1] if marker in candidate else Path(candidate).name
            return label + ' (`' + marker.strip('/') + '/' + relative + '`, fonte preparado local)'
        if candidate.startswith(('https:', 'http:', '#')):
            return '[' + label + '](' + candidate + ')'
        destination = (path.parent / candidate).resolve()
        if destination.suffix.lower() == '.json':
            audit = next((parent for parent in destination.parents
                          if parent.parent.name in {'audits', 'quasar940-adrenotools', 'SM-S926B'}), None)
            if audit and (audit / 'public' / destination.relative_to(audit)).exists():
                import os
                candidate = Path(os.path.relpath(audit / 'public' / destination.relative_to(audit), path.parent)).as_posix()
        elif destination.suffix.lower() == '.log':
            audit = next((parent for parent in destination.parents if parent.parent.name == 'audits'), None)
            if audit and (audit / 'public/log-index.json').exists():
                import os
                candidate = Path(os.path.relpath(audit / 'public/log-index.json', path.parent)).as_posix()
                label = 'Hash do registro local: ' + label
        return '[' + label + '](' + candidate + ')'
    text = re.sub(r'\[([^\]]+)\]\(([^)]+)\)', replace_link, text)
    path.write_text(text, encoding='utf-8', newline='\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--redact-device-identifier', action='append', default=[])
    args = parser.parse_args()
    redacted = set(args.redact_device_identifier)
    directories = sorted((ROOT / 'docs/reports/audits').iterdir())
    directories = [path for path in directories if path.is_dir()]
    for name in ('2026-10-14-owned-residual-raster', '2026-10-14-owned-residual-bc',
                 '2026-10-14-owned-residual-controls', '2026-10-14-owned-residual-msaa',
                 '2026-10-14-owned-residual-astc'):
        directories.append(ROOT / 'data/devices/SM-S926B' / name)
    for name in ('quasar4-minimal-20261014', 'quasar4-minimal-gpu-20261014',
                 'quasar4-own-diag-20261014', 'quasar4-owned-20261014', 'quasar4-owned-residual-20261014'):
        directories.append(ROOT / 'packages/quasar940-adrenotools' / name)
    total = sum(publish(path, redacted) for path in directories)
    for path in (ROOT / 'docs/reports/audits').rglob('*.md'):
        if 'public' not in path.parts:
            public_markdown(path)
    public_markdown(ROOT / 'docs/investigations/jimvulkan-minimal-audit-20261014.md')
    for path in (ROOT / 'quasar/radv-integration').glob('magellan-quasar4-*/README.md'):
        if 'minimal' in str(path) or 'own-' in str(path):
            public_markdown(path)
    print(f'owned_publication=PASS sessions={len(directories)} derivatives={total}')


if __name__ == '__main__':
    main()
