#!/usr/bin/env python3
"""Assemble the Uni2-ModSprites-Addon Mod for UNI2-IM.

Collects validated Type B variation packages from an inbox folder and/or
explicit --variants paths, stages them under <out>/UNI2-IM/Palettes/<Character>/
<Variation>/ (the layout read by the native UNI2-IM add-on), stages the
compiled native add-on under <out>/UNI2-IM/Addons/Uni2-ModSprites-Addon/
(addon.ini + menu.lua + Uni2ModSpritesAddon.dll), writes BUILD_INFO.json and optionally
produces a zip archive that can be extracted directly into the game folder
next to uni2.exe.

No game files are ever read or modified here, and no UNI2-IM binaries are
patched or redistributed. Standard library only.
"""
import argparse
import datetime
import hashlib
import json
import os
import re
import shutil
import sys
import tempfile
import zipfile
from pathlib import Path

PROJECT_NAME = 'Uni2-ModSprites-Addon'
PROJECT_VERSION = '0.1.0'
ADDON_ID = 'uni2-modsprites-addon'
ADDON_NATIVE = 'Uni2ModSpritesAddon.dll'
ADDON_MENU = 'menu.lua'
ADDON_FILES = ('addon.ini', ADDON_MENU, ADDON_NATIVE)
IGNORED_INBOX_NAMES = {'readme.md', 'readme.txt', '.gitkeep', '.gitignore', 'license', 'license.md'}
CHARACTER_ID_RE = re.compile(r'^chr\d{3}$')
SLUG_RE = re.compile(r'^[a-z0-9][a-z0-9._-]{0,63}$')
RESERVED_WINDOWS_NAMES = {
    'CON', 'PRN', 'AUX', 'NUL',
    *(f'COM{i}' for i in range(1, 10)),
    *(f'LPT{i}' for i in range(1, 10)),
}


class ValidationError(Exception):
    pass


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open('rb') as fh:
        for chunk in iter(lambda: fh.read(1024 * 1024), b''):
            h.update(chunk)
    return h.hexdigest()


def is_valid_slug(value) -> bool:
    return isinstance(value, str) and bool(SLUG_RE.match(value)) and '..' not in value


def is_valid_folder_name(value) -> bool:
    if not isinstance(value, str) or not value or len(value) > 80:
        return False
    if value[0] in ' .' or value[-1] in ' .':
        return False
    if any(ord(c) < 0x20 or ord(c) == 0x7f for c in value):
        return False
    if any(c in '<>:"/\\|?*' for c in value):
        return False
    return value.split('.')[0].upper() not in RESERVED_WINDOWS_NAMES


def is_safe_relative(value) -> bool:
    if not isinstance(value, str) or not value or value.startswith('/') or '\\' in value or ':' in value:
        return False
    parts = value.split('/')
    return all(p not in ('', '.', '..') for p in parts)


def load_manifest(package_dir: Path) -> dict:
    manifest_path = package_dir / 'manifest.json'
    if not manifest_path.is_file():
        raise ValidationError(f'{package_dir}: manifest.json is missing')
    try:
        manifest = json.loads(manifest_path.read_text(encoding='utf-8'))
    except (OSError, json.JSONDecodeError) as exc:
        raise ValidationError(f'{manifest_path}: cannot parse JSON: {exc}') from exc
    if not isinstance(manifest, dict):
        raise ValidationError(f'{manifest_path}: manifest must be a JSON object')
    return manifest


def validate_package_structure(package_dir: Path) -> dict:
    """Mirror the essential rules of the C++ validateVariantPackage.

    The C++ CLI is the authoritative validator (hashes, archive parsing, PNG
    round-trip) and is always invoked as a second check when available. This
    Python pass keeps assembly safe even when the CLI was not built.
    """
    manifest = load_manifest(package_dir)
    if manifest.get('format') != 1:
        raise ValidationError(f'{package_dir}: unsupported manifest format {manifest.get("format")!r}')
    if manifest.get('kind') != 'uni2-sprite-variant':
        raise ValidationError(f'{package_dir}: manifest kind must be uni2-sprite-variant')
    variant_id = manifest.get('id')
    if not is_valid_slug(variant_id):
        raise ValidationError(f'{package_dir}: manifest.id is not a valid slug')
    name = manifest.get('name')
    if not is_valid_folder_name(name):
        raise ValidationError(f'{package_dir}: manifest.name is not a safe folder name')
    if not isinstance(manifest.get('version'), str) or not manifest['version'] or len(manifest['version']) > 32:
        raise ValidationError(f'{package_dir}: manifest.version is required (at most 32 characters)')

    character = manifest.get('character')
    if not isinstance(character, dict):
        raise ValidationError(f'{package_dir}: manifest.character is missing')
    character_id = character.get('id')
    character_folder = character.get('folder')
    if not isinstance(character_id, str) or not CHARACTER_ID_RE.match(character_id):
        raise ValidationError(f'{package_dir}: manifest.character.id must be chrNNN')
    if not is_valid_folder_name(character_folder):
        raise ValidationError(f'{package_dir}: manifest.character.folder is not a safe folder name')

    safety = manifest.get('safety')
    if not isinstance(safety, dict):
        raise ValidationError(f'{package_dir}: manifest.safety is missing')
    if safety.get('gameplayDataModified') is not False or safety.get('ha6Modified') is not False \
            or safety.get('scriptFilesModified') is not False or safety.get('allowedTargetsOnly') is not True:
        raise ValidationError(f'{package_dir}: manifest.safety flags do not match the allowed visual-only policy')

    assets = manifest.get('assets')
    if not isinstance(assets, list) or not assets:
        raise ValidationError(f'{package_dir}: manifest.assets must be a non-empty list')
    cg_assets = 0
    for asset in assets:
        if not isinstance(asset, dict):
            raise ValidationError(f'{package_dir}: manifest.assets entries must be objects')
        target = asset.get('target')
        allowed_target = f'data/{character_id}/{character_id}.cg'
        if target != allowed_target:
            raise ValidationError(
                f'{package_dir}: asset target must be {allowed_target} (got {target!r}); '
                'only .cg sprite overrides are supported by the native add-on'
            )
        rel = asset.get('path')
        if not is_safe_relative(rel) or not rel.startswith('sprites/') or not rel.lower().endswith('.cg'):
            raise ValidationError(f'{package_dir}: unsafe or mismatched asset path {rel!r}')
        file_path = package_dir / rel
        if not file_path.is_file():
            raise ValidationError(f'{package_dir}: asset file is missing: {rel}')
        expected_size = asset.get('size')
        if not isinstance(expected_size, int) or expected_size <= 0 or file_path.stat().st_size != expected_size:
            raise ValidationError(f'{package_dir}: asset size check failed for {rel}')
        expected_sha = asset.get('sha256')
        if not isinstance(expected_sha, str) or sha256_file(file_path) != expected_sha.lower():
            raise ValidationError(f'{package_dir}: asset SHA-256 mismatch for {rel}')
        if file_path.read_bytes()[:11] != b'BMP Cutter3':
            raise ValidationError(f'{package_dir}: {rel} is not a BMP Cutter3 .cg archive')
        cg_assets += 1
    if cg_assets == 0:
        raise ValidationError(f'{package_dir}: package must provide a .cg asset')

    sprites = manifest.get('sprites')
    if not isinstance(sprites, list) or not sprites:
        raise ValidationError(f'{package_dir}: a .cg variation must list at least one edited sprite')
    for item in sprites:
        if not isinstance(item, dict):
            raise ValidationError(f'{package_dir}: manifest.sprites entries must be objects')
        rel = item.get('path')
        if not is_safe_relative(rel) or not rel.startswith('sprites/') or not rel.lower().endswith('.png'):
            raise ValidationError(f'{package_dir}: unsafe sprite path {rel!r}')
        file_path = package_dir / rel
        if not file_path.is_file():
            raise ValidationError(f'{package_dir}: sprite preview is missing: {rel}')
        if file_path.stat().st_size != item.get('size') or sha256_file(file_path) != str(item.get('sha256', '')).lower():
            raise ValidationError(f'{package_dir}: sprite hash/size mismatch for {rel}')

    palette = manifest.get('palette')
    if palette is not None:
        if not isinstance(palette, dict) or palette.get('path') != 'palette.pal':
            raise ValidationError(f'{package_dir}: manifest.palette must be null or reference palette.pal')
        pal_path = package_dir / 'palette.pal'
        if not pal_path.is_file():
            raise ValidationError(f'{package_dir}: palette.pal is declared but missing')
        if pal_path.stat().st_size != palette.get('size') or sha256_file(pal_path) != str(palette.get('sha256', '')).lower():
            raise ValidationError(f'{package_dir}: palette.pal hash/size mismatch')

    # Only expected files belong to a package; reject anything that could hide
    # a gameplay archive, script or executable inside a package we stage.
    allowed_top = {'manifest.json', 'palette.pal'}
    for entry in package_dir.rglob('*'):
        if entry.is_dir():
            continue
        rel = entry.relative_to(package_dir).as_posix()
        if rel in allowed_top:
            continue
        if rel.startswith('sprites/'):
            suffix = entry.suffix.lower()
            if suffix not in ('.cg', '.png'):
                raise ValidationError(f'{package_dir}: unexpected file inside sprites/: {rel}')
            if suffix == '.cg' and rel != f'sprites/{Path(rel).name}':
                raise ValidationError(f'{package_dir}: archive asset must live directly in sprites/: {rel}')
            continue
        raise ValidationError(f'{package_dir}: unexpected file in package: {rel}')

    return {
        'dir': package_dir,
        'manifest': manifest,
        'character_id': character_id,
        'character_folder': character_folder,
        'variant_id': variant_id,
        'variant_name': name,
        'version': manifest['version'],
        'cg_sha256': next(a['sha256'] for a in assets if a['target'].endswith('.cg')),
        'edited_sprites': len(sprites),
        'has_palette': palette is not None,
    }


def validate_addon_dir(addon_dir: Path) -> list[dict]:
    if not addon_dir.is_dir():
        raise ValidationError(f'add-on directory not found: {addon_dir}')
    missing = [name for name in ADDON_FILES if not (addon_dir / name).is_file()]
    if missing:
        raise ValidationError(f'{addon_dir}: missing add-on file(s): {", ".join(missing)}')
    ini_text = (addon_dir / 'addon.ini').read_text(encoding='utf-8', errors='replace')
    ini = {}
    for line in ini_text.splitlines():
        if '=' in line and not line.lstrip().startswith((';', '#')):
            key, value = line.split('=', 1)
            ini[key.strip().lower()] = value.strip()
    if ini.get('id') != ADDON_ID:
        raise ValidationError(f'{addon_dir}/addon.ini: Id must be {ADDON_ID}')
    if ini.get('native') != ADDON_NATIVE:
        raise ValidationError(f'{addon_dir}/addon.ini: Native must be {ADDON_NATIVE}')
    if ini.get('entry') != ADDON_MENU:
        raise ValidationError(f'{addon_dir}/addon.ini: Entry must be {ADDON_MENU}')
    menu_path = addon_dir / ADDON_MENU
    if menu_path.stat().st_size == 0:
        raise ValidationError(f'{addon_dir}/{ADDON_MENU}: menu script is empty')
    try:
        data = (addon_dir / ADDON_NATIVE).read_bytes()
    except OSError as exc:
        raise ValidationError(f'{addon_dir}/{ADDON_NATIVE}: cannot read: {exc}') from exc
    if len(data) < 64 or data[:2] != b'MZ':
        raise ValidationError(f'{addon_dir}/{ADDON_NATIVE}: not a Windows PE DLL')
    files = []
    for name in ADDON_FILES:
        path = addon_dir / name
        files.append({
            'name': name,
            'size': path.stat().st_size,
            'sha256': sha256_file(path),
        })
    return files


def find_packages_in_dir(root: Path, allow_self: bool = True) -> list[Path]:
    if allow_self and (root / 'manifest.json').is_file():
        return [root]
    found = sorted({p.parent for p in root.rglob('manifest.json') if p.is_file()})
    return found


def extract_zip_packages(zip_path: Path, temp_root: Path) -> list[Path]:
    target = Path(tempfile.mkdtemp(prefix='uni2mod-zip-', dir=temp_root))
    with zipfile.ZipFile(zip_path) as zf:
        for info in zf.infolist():
            name = info.filename
            if not is_safe_relative(name.rstrip('/')) and name not in ('', '/'):
                raise ValidationError(f'{zip_path}: unsafe path inside zip: {name!r}')
            if name.startswith('/') or '\\' in name or ':' in name:
                raise ValidationError(f'{zip_path}: unsafe path inside zip: {name!r}')
            if info.is_dir():
                continue
            dest = target / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            with zf.open(info) as src, dest.open('wb') as dst:
                shutil.copyfileobj(src, dst)
    packages = find_packages_in_dir(target, allow_self=True)
    if not packages:
        raise ValidationError(f'{zip_path}: no manifest.json found inside zip')
    return packages


def collect_inputs(inbox: Path | None, variants: list[str], temp_root: Path, errors: list[str]) -> list[Path]:
    packages: list[Path] = []

    def add_candidate(candidate: Path, origin: str):
        try:
            if candidate.suffix.lower() == '.zip':
                packages.extend(extract_zip_packages(candidate, temp_root))
            elif candidate.is_dir():
                if (candidate / 'manifest.json').is_file():
                    packages.append(candidate)
                else:
                    subs = find_packages_in_dir(candidate, allow_self=False)
                    if not subs:
                        errors.append(f'{origin}: no variation package (manifest.json) found in {candidate}')
                    packages.extend(subs)
            else:
                errors.append(f'{origin}: not a package directory or zip file: {candidate}')
        except (ValidationError, OSError, zipfile.BadZipFile) as exc:
            errors.append(f'{origin}: {exc}')

    if inbox and inbox.exists():
        for entry in sorted(inbox.iterdir()):
            if entry.name.startswith('.') or entry.name.lower() in IGNORED_INBOX_NAMES:
                continue
            add_candidate(entry, 'inbox')
    for raw in variants:
        if not raw:
            continue
        add_candidate(Path(raw), 'variants')

    # De-duplicate by resolved directory while keeping order.
    seen = set()
    unique = []
    for p in packages:
        key = str(p.resolve())
        if key not in seen:
            seen.add(key)
            unique.append(p)
    return unique


def run_cli_validation(cli: Path, package_dir: Path) -> tuple[bool, str]:
    import subprocess
    try:
        proc = subprocess.run(
            [str(cli), 'package', 'validate', '--package', str(package_dir), '--json'],
            capture_output=True, text=True, timeout=300,
        )
    except (OSError, subprocess.SubprocessError) as exc:
        return False, f'cannot run {cli}: {exc}'
    if proc.returncode != 0:
        return False, (proc.stdout.strip() or proc.stderr.strip() or f'exit code {proc.returncode}')
    try:
        payload = json.loads(proc.stdout)
    except json.JSONDecodeError:
        payload = None
    if isinstance(payload, dict) and payload.get('ok') is False:
        return False, str(payload.get('error', 'validation failed'))
    return True, ''


def copy_package(src: Path, dest: Path) -> None:
    if dest.exists():
        shutil.rmtree(dest)
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copytree(src, dest)


def write_zip(out_dir: Path, zip_path: Path) -> str:
    zip_path.parent.mkdir(parents=True, exist_ok=True)
    if zip_path.exists():
        zip_path.unlink()
    with zipfile.ZipFile(zip_path, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        for path in sorted(out_dir.rglob('*')):
            if path.is_file():
                zf.write(path, path.relative_to(out_dir).as_posix())
    return sha256_file(zip_path)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--repo', default=str(Path(__file__).resolve().parent.parent),
                    help='repository root (for defaults and notices)')
    ap.add_argument('--inbox', default=None,
                    help='inbox folder with package directories or .zip files (default: <repo>/inbox)')
    ap.add_argument('--variants', action='append', default=[],
                    help='extra package directory, package root or zip file (repeatable)')
    ap.add_argument('--out', required=True, help='output Mod directory')
    ap.add_argument('--zip', default='', help='optional output zip path (contents at zip root)')
    ap.add_argument('--addon-dir', default='',
                    help='directory with addon.ini, menu.lua and Uni2ModSpritesAddon.dll (default: <repo>/build/dist/Uni2-ModSprites-Addon)')
    ap.add_argument('--cli', default='',
                    help='path to uni2-sprite binary used for authoritative package validation')
    ap.add_argument('--overwrite', action='store_true', help='replace variations already staged in --out')
    ap.add_argument('--allow-empty', action='store_true', help='succeed even when no package is found')
    ap.add_argument('--require-packages', action='store_true', help='fail when no package is found')
    args = ap.parse_args(argv)

    repo = Path(args.repo).resolve()
    inbox = Path(args.inbox).resolve() if args.inbox else repo / 'inbox'
    out_dir = Path(args.out).resolve()
    cli = Path(args.cli).resolve() if args.cli else None
    addon_dir = Path(args.addon_dir).resolve() if args.addon_dir else (
        repo / 'build' / 'dist' / 'Uni2-ModSprites-Addon'
    )

    if cli and not cli.is_file():
        print(f'error: --cli binary not found: {cli}', file=sys.stderr)
        return 2

    warnings: list[str] = []
    errors: list[str] = []
    records: list[dict] = []

    try:
        addon_files = validate_addon_dir(addon_dir)
    except ValidationError as exc:
        print(f'error: {exc}', file=sys.stderr)
        print('hint: build the Windows add-on with tools/build_mod.ps1 or target uni2_modsprites_addon '
              'and pass --addon-dir <dir>', file=sys.stderr)
        return 1

    if not inbox.is_dir():
        warnings.append(f'inbox directory not found: {inbox}')

    with tempfile.TemporaryDirectory(prefix='uni2mod-') as temp:
        temp_root = Path(temp)
        candidates = collect_inputs(inbox, args.variants, temp_root, errors)
        if args.require_packages and not candidates and not errors:
            errors.append('no variation packages found')
        if not candidates and not errors and not args.allow_empty and not args.require_packages:
            warnings.append('no variation packages found; assembling a Mod with the add-on and no extra variations')

        validated: list[dict] = []
        for candidate in candidates:
            try:
                info = validate_package_structure(candidate)
            except ValidationError as exc:
                errors.append(str(exc))
                continue
            if cli is not None:
                ok, detail = run_cli_validation(cli, candidate)
                if not ok:
                    errors.append(f'{candidate}: uni2-sprite package validate failed: {detail}')
                    continue
            validated.append(info)

        if errors:
            for err in errors:
                print(f'error: {err}', file=sys.stderr)
            print(f'assembly aborted: {len(errors)} error(s)', file=sys.stderr)
            return 1

        out_dir.mkdir(parents=True, exist_ok=True)

        addon_dest = out_dir / 'UNI2-IM' / 'Addons' / 'Uni2-ModSprites-Addon'
        addon_dest.mkdir(parents=True, exist_ok=True)
        for item in addon_files:
            shutil.copy2(addon_dir / item['name'], addon_dest / item['name'])

        palettes_root = out_dir / 'UNI2-IM' / 'Palettes'
        palettes_root.mkdir(parents=True, exist_ok=True)

        # Refuse two different inputs that resolve to the same destination.
        destinations = {}
        for info in validated:
            key = f'{info["character_folder"]}/{info["variant_name"]}'
            if key in destinations:
                errors.append(f'duplicate variation destination Palettes/{key} from {destinations[key]} and {info["dir"]}')
            destinations[key] = str(info['dir'])
        if errors:
            for err in errors:
                print(f'error: {err}', file=sys.stderr)
            return 1

        for info in validated:
            key = f'{info["character_folder"]}/{info["variant_name"]}'
            dest = palettes_root / info['character_folder'] / info['variant_name']
            record = {
                'characterId': info['character_id'],
                'characterFolder': info['character_folder'],
                'variantId': info['variant_id'],
                'variantName': info['variant_name'],
                'version': info['version'],
                'cgSha256': info['cg_sha256'],
                'editedSprites': info['edited_sprites'],
                'hasPalette': info['has_palette'],
                'source': str(info['dir']),
                'destination': f'UNI2-IM/Palettes/{key}',
            }
            if dest.exists():
                if args.overwrite:
                    copy_package(info['dir'], dest)
                    record['status'] = 'replaced'
                else:
                    record['status'] = 'skipped-existing'
                    warnings.append(f'variation already staged and skipped (use --overwrite to replace): {key}')
            else:
                copy_package(info['dir'], dest)
                record['status'] = 'staged'
            records.append(record)

    for notice in ('LICENSE', 'THIRD_PARTY_NOTICES.md'):
        src = repo / notice
        if src.is_file():
            shutil.copy2(src, out_dir / notice)

    if not records:
        warnings.append('no variation packages staged; add packages to UNI2-IM/Palettes or rebuild with packages in inbox/')

    build_info = {
        'schemaVersion': 1,
        'project': PROJECT_NAME,
        'projectVersion': PROJECT_VERSION,
        'generatedAt': datetime.datetime.now(datetime.timezone.utc).replace(microsecond=0).isoformat(),
        'addon': {
            'included': True,
            'id': ADDON_ID,
            'apiVersion': 7,
            'directory': 'UNI2-IM/Addons/Uni2-ModSprites-Addon',
            'files': addon_files,
        },
        'layout': {
            'addon': 'UNI2-IM/Addons/Uni2-ModSprites-Addon/addon.ini + menu.lua + Uni2ModSpritesAddon.dll',
            'variations': 'UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/',
            'selection': 'UNI2-IM Mod tab > Sprite Variations window (writes Addon.uni2-modsprites-addon Enabled / Variation)',
        },
        'variations': records,
        'warnings': warnings,
    }
    info_path = out_dir / 'BUILD_INFO.json'
    info_path.write_text(json.dumps(build_info, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')

    zip_info = None
    if args.zip:
        zip_path = Path(args.zip).resolve()
        zip_sha = write_zip(out_dir, zip_path)
        zip_info = {
            'path': str(zip_path),
            'size': zip_path.stat().st_size,
            'sha256': zip_sha,
        }

    print(f'{PROJECT_NAME} {PROJECT_VERSION} Mod assembly')
    print(f'  output: {out_dir}')
    print('  add-on: UNI2-IM/Addons/Uni2-ModSprites-Addon')
    for item in addon_files:
        print(f'    {item["name"]} ({item["size"]} bytes, sha256 {item["sha256"]})')
    staged = sum(1 for r in records if r['status'] == 'staged')
    replaced = sum(1 for r in records if r['status'] == 'replaced')
    skipped = sum(1 for r in records if r['status'] == 'skipped-existing')
    print(f'  variations: {staged} staged, {replaced} replaced, {skipped} already present')
    for record in records:
        print(f'    [{record["status"]}] {record["destination"]}')
    for warning in warnings:
        print(f'  warning: {warning}')
    if zip_info:
        print(f'  zip: {zip_info["path"]} ({zip_info["size"]} bytes, sha256 {zip_info["sha256"]})')
    return 0


if __name__ == '__main__':
    sys.exit(main())
