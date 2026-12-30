#!/usr/bin/env python3
"""Assemble standalone Linux/Windows script packs for Uni2-ModSprites-Addon.

Each platform archive contains the user-facing CLI wrappers for that platform,
the shared read-only Lua examples, the platform README and the project LICENSE.
The archive has a single top-level folder and is published as a release asset
(``Uni2-ModSprites-Addon-<version>-scripts-<platform>.zip``). No binaries or
game files are included. Standard library only.
"""
import argparse
import hashlib
import os
import re
import sys
import zipfile
from pathlib import Path

PROJECT_NAME = 'Uni2-ModSprites-Addon'

PLATFORMS = {
    'linux': {
        'dir': 'linux',
        'extension': '.sh',
        'common': '_common.sh',
        'executable': True,
        'shebang': '#!/usr/bin/env bash',
    },
    'windows': {
        'dir': 'windows',
        'extension': '.ps1',
        'common': '_common.ps1',
        'executable': False,
        'shebang': '#Requires -Version 5.1',
    },
}

COMMANDS = (
    'uni2-sprite',
    'tool-info',
    'game-list',
    'import-character',
    'palette-info',
    'palette-set',
    'palette-reset',
    'export-bundle',
    'import-bundle',
    'export-diagnostics',
    'build-variation',
    'validate-package',
    'install-variation',
    'list-packages',
    'run-lua',
)

LUA_EXAMPLES = (
    'project-summary.lua',
    'palette-summary.lua',
    'list-edited.lua',
)

ZIP_TIMESTAMP = (2026, 1, 1, 0, 0, 0)


class AssemblyError(Exception):
    pass


def read_version(repo: Path) -> str:
    path = repo / 'src' / 'core' / 'include' / 'sprite' / 'Version.h'
    if not path.is_file():
        raise AssemblyError(f'missing version header: {path}')
    text = path.read_text(encoding='utf-8')
    match = re.search(r'kVersion\s*=\s*"([^"]+)"', text)
    if not match:
        raise AssemblyError('could not read kVersion from Version.h')
    return match.group(1)


def collect_files(repo: Path, platform: str):
    spec = PLATFORMS[platform]
    source_dir = repo / 'scripts' / spec['dir']
    entries = []

    def add(arcname: str, path: Path, executable: bool = False):
        if not path.is_file():
            raise AssemblyError(f'missing required file: {path.relative_to(repo)}')
        data = path.read_bytes()
        if not data:
            raise AssemblyError(f'empty required file: {path.relative_to(repo)}')
        entries.append((arcname, data, executable))

    add('README.md', source_dir / 'README.md')
    add('LICENSE', repo / 'LICENSE')
    add(spec['common'], source_dir / spec['common'], spec['executable'])
    for name in COMMANDS:
        filename = f'{name}{spec["extension"]}'
        path = source_dir / filename
        add(filename, path, spec['executable'])
    for name in LUA_EXAMPLES:
        add(f'lua/{name}', repo / 'scripts' / 'lua' / name)

    # Every platform wrapper starts with its expected directive/shebang.
    for arcname, data, _ in entries:
        if arcname == spec['common'] or not arcname.endswith(spec['extension']):
            continue
        text = data.decode('utf-8')
        if not text.startswith(spec['shebang']):
            raise AssemblyError(f'{arcname} does not start with {spec["shebang"]!r}')
        if '/home/mrwest' in text:
            raise AssemblyError(f'{arcname} contains a personal path')
    return entries


def build_archive(repo: Path, platform: str, version: str, out_dir: Path) -> Path:
    entries = collect_files(repo, platform)
    out_dir.mkdir(parents=True, exist_ok=True)
    stem = f'{PROJECT_NAME}-{version}-scripts-{platform}'
    output = out_dir / f'{stem}.zip'
    tmp = output.with_suffix('.zip.tmp')
    with zipfile.ZipFile(tmp, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for arcname, data, executable in entries:
            info = zipfile.ZipInfo(f'{stem}/{arcname}', date_time=ZIP_TIMESTAMP)
            info.compress_type = zipfile.ZIP_DEFLATED
            mode = 0o755 if executable else 0o644
            info.external_attr = mode << 16
            archive.writestr(info, data)
    os.replace(tmp, output)

    # Verify the archive can be reopened and every expected entry is present.
    expected = {f'{stem}/{arcname}' for arcname, _, _ in entries}
    with zipfile.ZipFile(output, 'r') as archive:
        bad = archive.testzip()
        if bad is not None:
            raise AssemblyError(f'corrupt archive entry: {bad}')
        names = set(archive.namelist())
        if names != expected:
            raise AssemblyError('archive contents do not match the expected file list')
    return output


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open('rb') as handle:
        for chunk in iter(lambda: handle.read(1 << 16), b''):
            digest.update(chunk)
    return digest.hexdigest()


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description='Assemble Linux/Windows script packs')
    parser.add_argument('--repo', default=str(Path(__file__).resolve().parent.parent),
                        help='repository root (default: parent of tools/)')
    parser.add_argument('--platform', choices=('linux', 'windows', 'all'), default='all')
    parser.add_argument('--version', default='', help='version label (default: read Version.h)')
    parser.add_argument('--out', default='', help='output directory (default: <repo>/dist)')
    args = parser.parse_args(argv)

    repo = Path(args.repo).resolve()
    out_dir = Path(args.out).resolve() if args.out else repo / 'dist'
    try:
        version = args.version.strip() or read_version(repo)
        if not re.fullmatch(r'[0-9A-Za-z._-]+', version):
            raise AssemblyError(f'invalid version label: {version!r}')
        platforms = ('linux', 'windows') if args.platform == 'all' else (args.platform,)
        for platform in platforms:
            output = build_archive(repo, platform, version, out_dir)
            print(f'Script pack: {output} ({output.stat().st_size} bytes)')
            print(f'  sha256: {sha256_file(output)}')
    except AssemblyError as exc:
        print(f'error: {exc}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
