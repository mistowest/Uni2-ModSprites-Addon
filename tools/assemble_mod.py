#!/usr/bin/env python3
"""Assemble the Uni2-ModSprites-Addon Mod for UNI2-IM.

Collects validated Type B variation packages from an inbox folder and/or
explicit --variants paths, compiles them to manifest format 2 and stages them
under <out>/UNI2-IM/Packs/ModSprites/<Character>/<Variation>/ (the layout read
by the native UNI2-IM add-on). For every valid variation a selectable
<Variation>.pal palette is generated under <out>/UNI2-IM/Palettes/<Character>/
from the package palette.pal or, when absent, from the .cg embedded palette
(index 0 normalized to the stock colour and alpha forced opaque). The compiled
native add-on is staged under <out>/UNI2-IM/Addons/Uni2-ModSprites-Addon/
(addon.ini + menu.lua + Uni2ModSpritesAddon.dll), BUILD_INFO.json is written
and optionally a zip archive that can be extracted directly into the game
folder next to uni2.exe is produced.

Legacy format 1 packages with PNG previews are accepted as input and compiled
without copying their PNG files. Staged format 2 packages contain manifest.json,
sprites/chrNNN.cg (battle) plus optional sprites/csel_chrNNN.cg and
sprites/ava_chrNNN.cg derived archives, and optional palette.pal; the
assembler refuses PNG files
under UNI2-IM/Packs/ModSprites and UNI2-IM/Palettes. Existing unrelated .pal
files are never overwritten.

No game files are ever read or modified here, and no UNI2-IM binaries are
patched or redistributed. Standard library only.
"""
import argparse
import copy
import datetime
import hashlib
import json
import os
import re
import shutil
import struct
import sys
import tempfile
import zipfile
from pathlib import Path

PROJECT_NAME = 'Uni2-ModSprites-Addon'
PROJECT_VERSION = '0.3.0'
ADDON_ID = 'uni2-modsprites-addon'
ADDON_NATIVE = 'Uni2ModSpritesAddon.dll'
ADDON_MENU = 'menu.lua'
ADDON_FILES = ('addon.ini', ADDON_MENU, ADDON_NATIVE)
IGNORED_INBOX_NAMES = {'readme.md', 'readme.txt', '.gitkeep', '.gitignore', 'license', 'license.md'}
CHARACTER_ID_RE = re.compile(r'^chr\d{3}$')
SLUG_RE = re.compile(r'^[a-z0-9][a-z0-9._-]{0,63}$')
SHA256_RE = re.compile(r'^[0-9a-f]{64}$')
RESERVED_WINDOWS_NAMES = {
    'CON', 'PRN', 'AUX', 'NUL',
    *(f'COM{i}' for i in range(1, 10)),
    *(f'LPT{i}' for i in range(1, 10)),
}

LEGACY_VARIANT_FORMAT = 1
VARIANT_FORMAT = 2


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
    if not isinstance(value, str) or not value or len(value) > 240:
        return False
    if value.startswith('/') or value.endswith('/') or '\\' in value or ':' in value:
        return False
    parts = value.split('/')
    for part in parts:
        if not part or part in ('.', '..') or part.startswith('.') or part.endswith(' '):
            return False
        if not re.fullmatch(r'[A-Za-z0-9._-]+', part):
            return False
        if part.split('.')[0].upper() in RESERVED_WINDOWS_NAMES:
            return False
    return True


def is_sha256(value) -> bool:
    return isinstance(value, str) and bool(SHA256_RE.match(value))


def is_nonneg_int(value) -> bool:
    return isinstance(value, int) and not isinstance(value, bool) and value >= 0


def load_manifest(package_dir: Path) -> dict:
    manifest_path = package_dir / 'manifest.json'
    if not manifest_path.is_file() or manifest_path.is_symlink():
        raise ValidationError(f'{package_dir}: manifest.json is missing')
    try:
        manifest = json.loads(manifest_path.read_text(encoding='utf-8'))
    except (OSError, json.JSONDecodeError) as exc:
        raise ValidationError(f'{manifest_path}: cannot parse JSON: {exc}') from exc
    if not isinstance(manifest, dict):
        raise ValidationError(f'{manifest_path}: manifest must be a JSON object')
    return manifest


# Minimal mirror of CgFile::parse for package validation. It checks the table
# and in-place span invariants and returns supported image dimensions;
# authoritative pixel/PNG validation still happens in the C++ CLI when built.
CG_MAGIC = b'BMP Cutter3'
CG_TABLE_OFFSET = 0x2014
CG_TABLE_HEADER_BYTES = 48
CG_INDEX_COUNT = 3000
CG_IMAGE_HEADER_BYTES = 72
CG_ALIGNMENT_BYTES = 24
CG_DATA_START = CG_TABLE_OFFSET + CG_TABLE_HEADER_BYTES + CG_INDEX_COUNT * 4 + 4
CG_MAX_ALIGNMENTS = 4_000_000
CG_MAX_BOUNDS = 8192
CG_MAX_PAGES = 65_535


def parse_cg_metadata(data: bytes) -> list[dict | None]:
    if len(data) < CG_DATA_START:
        raise ValidationError('file is too small to be a BMP Cutter3 container')
    if data[:11] != CG_MAGIC:
        raise ValidationError("missing 'BMP Cutter3' signature")
    table = CG_TABLE_OFFSET
    pages, _unknown, align_count, image_count = struct.unpack_from('<IIII', data, table)
    if image_count == 0 or image_count >= CG_INDEX_COUNT:
        raise ValidationError(f'invalid image count {image_count}')
    if align_count > CG_MAX_ALIGNMENTS:
        raise ValidationError(f'invalid alignment count {align_count}')
    if pages > CG_MAX_PAGES:
        raise ValidationError(f'invalid page count {pages}')
    indices_offset = table + CG_TABLE_HEADER_BYTES
    align_offset = struct.unpack_from('<I', data, indices_offset + CG_INDEX_COUNT * 4)[0]
    if align_offset + align_count * CG_ALIGNMENT_BYTES > len(data):
        raise ValidationError('alignment table lies outside the file')
    alignments = []
    for index in range(align_count):
        pos = align_offset + index * CG_ALIGNMENT_BYTES
        ax, ay, aw, ah = struct.unpack_from('<iiii', data, pos)
        sx, sy, source_image, copy_flag = struct.unpack_from('<hhhh', data, pos + 16)
        if aw < 0 or ah < 0 or aw > CG_MAX_BOUNDS or ah > CG_MAX_BOUNDS:
            raise ValidationError(f'alignment {index} has invalid dimensions')
        alignments.append((ax, ay, aw, ah, sx, sy, source_image, copy_flag))

    images: list[dict | None] = []
    spans: list[tuple[int, int]] = []
    any_copy = False
    any_unsupported = False
    pixel_bytes = 0
    out_of_bounds = 0
    for index in range(image_count):
        image_offset = struct.unpack_from('<I', data, indices_offset + index * 4)[0]
        if image_offset == 0:
            images.append(None)
            continue
        if image_offset + CG_IMAGE_HEADER_BYTES > len(data):
            raise ValidationError(f'image {index} has an invalid offset')
        pos = image_offset + 32
        type_id, canvas_w, canvas_h, bpp, x1, y1, x2, y2, align_start, align_length = struct.unpack_from(
            '<iiiiiiiiII', data, pos)
        if type_id == -1:
            images.append(None)
            continue
        if type_id != 0 or bpp != 8:
            images.append(None)
            any_unsupported = True
            continue
        width = x2 - x1 + 1
        height = y2 - y1 + 1
        if width <= 0 or height <= 0 or width > CG_MAX_BOUNDS or height > CG_MAX_BOUNDS:
            raise ValidationError(f'image {index} has invalid bounds')
        if align_start + align_length > align_count:
            raise ValidationError(f'image {index} references alignments outside the table')
        pixel_offset = image_offset + CG_IMAGE_HEADER_BYTES
        cursor = 0
        for k in range(align_length):
            ax, ay, aw, ah, _sx, _sy, _source, copy_flag = alignments[align_start + k]
            byte_count = aw * ah
            if pixel_offset + cursor + byte_count > len(data):
                raise ValidationError(f'image {index} has pixel data outside the file')
            data_offset = pixel_offset + cursor
            cursor += byte_count
            if copy_flag != 0:
                any_copy = True
            if aw > 0 and ah > 0:
                if ax < x1 or ay < y1 or ax + aw - 1 > x2 or ay + ah - 1 > y2:
                    out_of_bounds += 1
                spans.append((data_offset, data_offset + byte_count))
        pixel_bytes += cursor
        images.append({'id': index, 'width': width, 'height': height})

    spans.sort()
    overlaps = sum(1 for i in range(1, len(spans)) if spans[i][0] < spans[i - 1][1])
    in_place_safe = overlaps == 0 and out_of_bounds == 0 and not any_copy and not any_unsupported
    if not in_place_safe:
        raise ValidationError('asset .cg is not safe for in-place sprite editing')
    if not any(image is not None for image in images):
        raise ValidationError('asset .cg contains no supported images')
    return images


# Minimal mirror of the C++ palette formats (raw 1024-byte row, legacy 136-byte
# UIPL header, counted UNI2-IM palette with optional effect block and trailer,
# and the generated single-row UNI2IMPL format). Kept byte-identical with
# Palette.cpp/PalFile.cpp so the add-on adopts staged palettes as current.
PAL_ROW_BYTES = 1024
PAL_LEGACY_HEADER_BYTES = 4 + 4 + 32 + 32 + 64
PAL_TRAILER_MAGIC = b'UNI2IMPL'
PAL_INFO_BYTES = 32 + 32 + 64
PAL_TRAILER_BYTES = 8 + PAL_INFO_BYTES
PAL_EFFECT_MAGIC = b'UI2E'
PAL_LEGACY_MAGIC = b'UIPL'
GENERATED_PALETTE_CREATOR = b'Uni2-ModSprites-Addon'
GENERATED_PALETTE_MARKER = b'Generated by Uni2-ModSprites-Addon'
STOCK_INDEX0 = bytes((0, 140, 74, 255))


def _pal_info_bytes(data: bytes) -> dict:
    def field(offset: int, size: int) -> bytes:
        chunk = data[offset:offset + size]
        end = chunk.find(b'\0')
        if end >= 0:
            chunk = chunk[:end]
        return chunk
    return {
        'name': field(0, 32),
        'creator': field(32, 32),
        'description': field(64, 64),
    }


def parse_pal_file(data: bytes) -> tuple[bytes, dict]:
    """Parse one palette row and its optional trailer info (mirrors pal::parseFile)."""
    info = {'name': b'', 'creator': b'', 'description': b''}
    if len(data) == PAL_ROW_BYTES:
        return data, info
    if len(data) == PAL_LEGACY_HEADER_BYTES + PAL_ROW_BYTES and data[:4] == PAL_LEGACY_MAGIC:
        info = _pal_info_bytes(data[8:8 + PAL_INFO_BYTES])
        return data[PAL_LEGACY_HEADER_BYTES:PAL_LEGACY_HEADER_BYTES + PAL_ROW_BYTES], info
    if len(data) <= 16:
        raise ValidationError(f'palette file is too small ({len(data)} bytes)')
    count = struct.unpack_from('<I', data, 0)[0]
    if count > 0 and count * PAL_ROW_BYTES + 4 <= len(data):
        start = 4
        row_count = count
    else:
        count = struct.unpack_from('<I', data, 12)[0]
        if count > 0 and count * PAL_ROW_BYTES + 16 <= len(data):
            start = 16
            row_count = count
        else:
            raise ValidationError('palette file is neither a raw row, a legacy UIPL container nor a counted palette')
    row = data[start:start + PAL_ROW_BYTES]
    after = start + PAL_ROW_BYTES
    # Mirrors skipEffectBlock(): optional 1024-byte block for multi-row
    # palettes, or a compact UI2E block for single-row palettes.
    if after < len(data):
        if row_count >= 2:
            if len(data) - after >= PAL_ROW_BYTES:
                after += PAL_ROW_BYTES
        elif len(data) - after >= 6 and data[after:after + 4] == PAL_EFFECT_MAGIC:
            records = struct.unpack_from('<H', data, after + 4)[0]
            if after + 6 + records * 4 <= len(data):
                after += 6 + records * 4
    if len(data) >= after + PAL_TRAILER_BYTES and data[after:after + 8] == PAL_TRAILER_MAGIC:
        info = _pal_info_bytes(data[after + 8:after + 8 + PAL_INFO_BYTES])
    return row, info


def _palette_field(data: bytes, field_size: int, max_bytes: int) -> bytes:
    return data[:max_bytes].ljust(field_size, b'\0')


def serialize_generated_palette(row: bytes, name: str, creator: bytes, description: bytes) -> bytes:
    if len(row) != PAL_ROW_BYTES:
        raise ValidationError('generated palette row must be exactly 1024 bytes')
    out = bytearray()
    out += struct.pack('<IIII', 0x0000ffff, 1, 0, 1)
    out += row
    out += PAL_TRAILER_MAGIC
    out += _palette_field(name.encode('utf-8'), 32, 31)
    out += _palette_field(creator, 32, 31)
    out += _palette_field(description, 64, 63)
    return bytes(out)


def build_generated_palette(variation_folder: str, row: bytes, info: dict | None,
                            from_package_palette: bool) -> tuple[bytes, str]:
    """Build the selectable palette exactly like ModSpritesAddon.cpp."""
    if from_package_palette:
        source_info = info or {'name': b'', 'creator': b'', 'description': b''}
        creator = source_info.get('creator') or GENERATED_PALETTE_CREATOR
        description = GENERATED_PALETTE_MARKER
        source_description = source_info.get('description', b'')
        if source_description and GENERATED_PALETTE_MARKER not in source_description:
            description += b' - ' + source_description
        source = 'palette.pal'
    else:
        normalised = bytearray(row)
        normalised[0:4] = STOCK_INDEX0
        for index in range(256):
            normalised[index * 4 + 3] = 255
        row = bytes(normalised)
        creator = GENERATED_PALETTE_CREATOR
        description = GENERATED_PALETTE_MARKER
        source = 'embedded'
    return serialize_generated_palette(row, variation_folder, creator, description), source


def embedded_palette_row(cg_data: bytes) -> bytes:
    if len(cg_data) < 0x14 + PAL_ROW_BYTES:
        raise ValidationError('cg file is too small to contain an embedded palette')
    return cg_data[0x14:0x14 + PAL_ROW_BYTES]


def is_generated_palette_for(data: bytes, variation_folder: str) -> bool:
    try:
        _, info = parse_pal_file(data)
    except ValidationError:
        return False
    return info.get('name') == variation_folder.encode('utf-8') and \
        GENERATED_PALETTE_MARKER in info.get('description', b'')


VISUAL_TARGET_KINDS = ('battle', 'csel', 'ava')


def visual_target_for(kind: str, character_id: str) -> tuple[str, str]:
    if kind == 'battle':
        return f'data/{character_id}/{character_id}.cg', f'sprites/{character_id}.cg'
    if kind == 'csel':
        return f'data/_csel/csel_{character_id}.cg', f'sprites/csel_{character_id}.cg'
    return f'grpdat/Network/new/avater/ava_{character_id}.cg', f'sprites/ava_{character_id}.cg'


def classify_visual_target(target, character_id: str):
    for kind in VISUAL_TARGET_KINDS:
        allowed, rel = visual_target_for(kind, character_id)
        if target == allowed:
            return kind, rel
    return None, None


def validate_package_structure(package_dir: Path) -> dict:
    """Validate a format 1 or format 2 variation package directory.

    The C++ CLI is the authoritative validator (including PNG pixel round-trip
    for legacy packages) and is invoked as a second check when available. This
    Python pass keeps compilation and assembly safe even without the CLI.
    Format 2 packages may carry the battle .cg plus optional csel/ava derived
    .cg archives; legacy format 1 carries only the battle .cg and PNG previews.
    """
    manifest = load_manifest(package_dir)
    fmt = manifest.get('format')
    if fmt not in (LEGACY_VARIANT_FORMAT, VARIANT_FORMAT):
        raise ValidationError(f'{package_dir}: unsupported manifest format {fmt!r}')
    legacy = fmt == LEGACY_VARIANT_FORMAT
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
    if not isinstance(assets, list) or not 1 <= len(assets) <= 3:
        raise ValidationError(f'{package_dir}: manifest.assets must contain between 1 and 3 .cg assets')

    expected = {'manifest.json'}

    def validate_sprite_list(items, cg_images, asset_rel, ctx_prefix):
        if not isinstance(items, list) or not items:
            raise ValidationError(f'{ctx_prefix} must list at least one edited sprite')
        seen_ids: set[int] = set()
        compiled = []
        sprite_paths: set[str] = set()
        for index, item in enumerate(items):
            if not isinstance(item, dict):
                raise ValidationError(f'{ctx_prefix}[{index}] must be an object')
            ctx = f'{ctx_prefix}[{index}]'
            if not legacy:
                extra = sorted(set(item) - {'id', 'width', 'height'})
                if extra:
                    raise ValidationError(f'{ctx}: unsupported field(s) in format 2: {", ".join(extra)}')
            sprite_id = item.get('id')
            if not is_nonneg_int(sprite_id) or sprite_id >= len(cg_images):
                raise ValidationError(f'{ctx}: sprite id is out of range for {asset_rel}')
            if sprite_id in seen_ids:
                raise ValidationError(f'{ctx}: duplicate sprite id {sprite_id}')
            seen_ids.add(sprite_id)
            width = item.get('width')
            height = item.get('height')
            if not is_nonneg_int(width) or not is_nonneg_int(height):
                raise ValidationError(f'{ctx}: width and height must be non-negative integers')
            info = cg_images[sprite_id]
            if info is None:
                raise ValidationError(f'{ctx}: references an unsupported image slot')
            if width != info['width'] or height != info['height']:
                raise ValidationError(f'{ctx}: dimensions do not match cg image bounds')
            if legacy:
                rel = item.get('path')
                if not is_safe_relative(rel) or not rel.startswith('sprites/') or not rel.lower().endswith('.png') \
                        or '/' in rel[len('sprites/'):]:
                    raise ValidationError(f'{ctx}: unsafe sprite path {rel!r}')
                file_path = package_dir / rel
                if file_path.is_symlink() or not file_path.is_file():
                    raise ValidationError(f'{ctx}: sprite preview is missing: {rel}')
                size = item.get('size')
                sha = item.get('sha256')
                if not is_nonneg_int(size) or file_path.stat().st_size != size \
                        or not is_sha256(sha) or sha256_file(file_path) != sha:
                    raise ValidationError(f'{ctx}: sprite hash/size mismatch for {rel}')
                sprite_paths.add(rel)
            compiled.append({'id': sprite_id, 'width': width, 'height': height})
        compiled.sort(key=lambda s: s['id'])
        return compiled, sprite_paths

    asset_infos = []
    seen_targets: set[str] = set()
    for ai, asset in enumerate(assets):
        actx = f'{package_dir}: manifest.assets[{ai}]'
        if not isinstance(asset, dict):
            raise ValidationError(f'{package_dir}: manifest.assets entries must be objects')
        target = asset.get('target')
        kind, expected_rel = classify_visual_target(target, character_id)
        if kind is None:
            raise ValidationError(
                f'{actx}: asset target must be data/{character_id}/{character_id}.cg, '
                f'data/_csel/csel_{character_id}.cg or grpdat/Network/new/avater/ava_{character_id}.cg '
                f'(got {target!r})'
            )
        if ai == 0 and kind != 'battle':
            raise ValidationError(f'{actx}: first asset must be the battle archive {expected_rel}')
        if kind == 'battle' and ai != 0:
            raise ValidationError(f'{package_dir}: battle archive must be the first manifest asset')
        if legacy and kind != 'battle':
            raise ValidationError(f'{package_dir}: manifest format 1 allows only the battle archive target')
        if target in seen_targets:
            raise ValidationError(f'{actx}: duplicate asset target {target!r}')
        seen_targets.add(target)
        if not legacy:
            allowed_fields = {'target', 'path', 'size', 'sha256'}
            if kind != 'battle':
                allowed_fields.add('sprites')
            extra = sorted(set(asset) - allowed_fields)
            if extra:
                raise ValidationError(f'{actx}: unsupported field(s) in format 2: {", ".join(extra)}')
        asset_rel = asset.get('path')
        if asset_rel != expected_rel:
            raise ValidationError(f'{actx}: asset path must be {expected_rel} (got {asset_rel!r})')
        asset_path = package_dir / asset_rel
        if asset_path.is_symlink() or not asset_path.is_file():
            raise ValidationError(f'{package_dir}: asset file is missing: {asset_rel}')
        expected_size = asset.get('size')
        if not is_nonneg_int(expected_size) or expected_size <= 0 or asset_path.stat().st_size != expected_size:
            raise ValidationError(f'{package_dir}: asset size check failed for {asset_rel}')
        expected_sha = asset.get('sha256')
        if not is_sha256(expected_sha) or sha256_file(asset_path) != expected_sha:
            raise ValidationError(f'{package_dir}: asset SHA-256 mismatch for {asset_rel}')
        try:
            cg_images = parse_cg_metadata(asset_path.read_bytes())
        except ValidationError as exc:
            raise ValidationError(f'{package_dir}: {asset_rel}: {exc}') from exc

        if kind == 'battle':
            sprites = manifest.get('sprites')
        else:
            sprites = asset.get('sprites')
            if sprites is None:
                raise ValidationError(f'{actx}.sprites is required for optional derived archives')
        compiled, sprite_paths = validate_sprite_list(
            sprites, cg_images, asset_rel, f'manifest.sprites' if kind == 'battle' else f'{actx}.sprites')
        expected.add(asset_rel)
        expected.update(sprite_paths)
        asset_infos.append({
            'target': target,
            'kind': kind,
            'rel': asset_rel,
            'size': expected_size,
            'sha256': expected_sha,
            'images': len(cg_images),
            'sprites': compiled,
            'sprite_ids': [s['id'] for s in compiled],
        })

    palette_row = None
    palette_info = None
    palette = manifest.get('palette')
    if palette is not None:
        if not isinstance(palette, dict) or palette.get('path') != 'palette.pal':
            raise ValidationError(f'{package_dir}: manifest.palette must be null or reference palette.pal')
        pal_path = package_dir / 'palette.pal'
        if pal_path.is_symlink() or not pal_path.is_file():
            raise ValidationError(f'{package_dir}: palette.pal is declared but missing')
        if not is_nonneg_int(palette.get('size')) or pal_path.stat().st_size != palette.get('size') \
                or not is_sha256(palette.get('sha256')) or sha256_file(pal_path) != palette.get('sha256'):
            raise ValidationError(f'{package_dir}: palette.pal hash/size mismatch')
        try:
            palette_row, palette_info = parse_pal_file(pal_path.read_bytes())
        except ValidationError as exc:
            raise ValidationError(f'{package_dir}: palette.pal does not parse: {exc}') from exc

    # Only the exact declared regular files may exist; symlinks are always
    # rejected. Format 2 never permits PNG previews.
    if palette is not None:
        expected.add('palette.pal')
    for dirpath, dirnames, filenames in os.walk(package_dir, topdown=True, followlinks=False):
        base = Path(dirpath)
        for dirname in list(dirnames):
            entry = base / dirname
            if entry.is_symlink():
                raise ValidationError(f'{package_dir}: symlinks are not allowed in a variation package: {entry}')
        for filename in filenames:
            entry = base / filename
            rel = entry.relative_to(package_dir).as_posix()
            if entry.is_symlink():
                raise ValidationError(f'{package_dir}: symlinks are not allowed in a variation package: {entry}')
            if not entry.is_file():
                raise ValidationError(f'{package_dir}: non-regular file in package: {rel}')
            if not legacy and entry.suffix.lower() == '.png':
                raise ValidationError(f'{package_dir}: PNG files are not allowed in manifest format 2: {rel}')
            if rel not in expected:
                raise ValidationError(f'{package_dir}: unexpected file in variation package: {rel}')

    primary = asset_infos[0]
    return {
        'dir': package_dir,
        'manifest': manifest,
        'manifest_format': fmt,
        'compiled_sprites': primary['sprites'],
        'character_id': character_id,
        'character_folder': character_folder,
        'variant_id': variant_id,
        'variant_name': name,
        'version': manifest['version'],
        'asset_rel': primary['rel'],
        'cg_sha256': primary['sha256'],
        'edited_sprites': len(primary['sprites']),
        'assets': asset_infos,
        'has_palette': palette is not None,
        'palette_row': palette_row,
        'palette_info': palette_info,
    }


def compile_package(info: dict, dest: Path) -> dict:
    """Write a manifest format 2 package from validated metadata."""
    src: Path = info['dir']
    manifest = copy.deepcopy(info['manifest'])
    manifest['format'] = VARIANT_FORMAT
    manifest['sprites'] = copy.deepcopy(info['compiled_sprites'])
    compiled_assets = []
    for asset in info['assets']:
        entry = {
            'target': asset['target'],
            'path': asset['rel'],
            'size': asset['size'],
            'sha256': asset['sha256'],
        }
        if asset['kind'] != 'battle':
            entry['sprites'] = copy.deepcopy(asset['sprites'])
        compiled_assets.append(entry)
    manifest['assets'] = compiled_assets

    dest.mkdir(parents=True, exist_ok=True)
    for asset in info['assets']:
        asset_dest = dest / asset['rel']
        asset_dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src / asset['rel'], asset_dest)
    if info['has_palette']:
        shutil.copy2(src / 'palette.pal', dest / 'palette.pal')
    (dest / 'manifest.json').write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2) + '\n', encoding='utf-8'
    )
    compiled = validate_package_structure(dest)
    if compiled['manifest_format'] != VARIANT_FORMAT:
        raise ValidationError(f'{dest}: compiled package did not use manifest format 2')
    compiled['source_manifest_format'] = info['manifest_format']
    compiled['source_dir'] = info['dir']
    compiled['compiled_dir'] = dest
    if compiled['has_palette']:
        generated, palette_source = build_generated_palette(
            compiled['variant_name'], compiled['palette_row'], compiled['palette_info'], True)
    else:
        cg_data = (dest / compiled['asset_rel']).read_bytes()
        generated, palette_source = build_generated_palette(
            compiled['variant_name'], embedded_palette_row(cg_data), None, False)
    compiled['generated_palette'] = generated
    compiled['palette_source'] = palette_source
    compiled['palette_file'] = f"{compiled['variant_name']}.pal"
    compiled['palette_target'] = f"Palettes/{compiled['character_folder']}/{compiled['palette_file']}"
    return compiled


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
    found = sorted({p.parent for p in root.rglob('manifest.json') if p.is_file() and not p.is_symlink()})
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
    shutil.copytree(src, dest, symlinks=True)


def find_pngs(root: Path) -> list[Path]:
    if not root.exists():
        return []
    return sorted(p for p in root.rglob('*') if p.is_file() and p.suffix.lower() == '.png')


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
        compiled_root = temp_root / 'compiled'
        candidates = collect_inputs(inbox, args.variants, temp_root, errors)
        if args.require_packages and not candidates and not errors:
            errors.append('no variation packages found')
        if not candidates and not errors and not args.allow_empty and not args.require_packages:
            warnings.append('no variation packages found; assembling a Mod with the add-on and no extra variations')

        validated: list[dict] = []
        for index, candidate in enumerate(candidates):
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
            try:
                compiled = compile_package(info, compiled_root / f'package-{index}')
            except (ValidationError, OSError) as exc:
                errors.append(f'{candidate}: compile to format 2 failed: {exc}')
                continue
            if cli is not None:
                ok, detail = run_cli_validation(cli, compiled['compiled_dir'])
                if not ok:
                    errors.append(f'{candidate}: compiled format 2 package failed CLI validation: {detail}')
                    continue
            validated.append(compiled)

        if errors:
            for err in errors:
                print(f'error: {err}', file=sys.stderr)
            print(f'assembly aborted: {len(errors)} error(s)', file=sys.stderr)
            return 1

        out_dir.mkdir(parents=True, exist_ok=True)

        addon_dest = out_dir / 'UNI2-IM' / 'Addons' / 'Uni2-ModSprites-Addon'
        packages_root = out_dir / 'UNI2-IM' / 'Packs' / 'ModSprites'
        palettes_root = out_dir / 'UNI2-IM' / 'Palettes'

        # Refuse two different inputs that resolve to the same destination
        # (case-insensitively, matching Windows path semantics).
        destinations = {}
        for info in validated:
            key = f'{info["character_folder"]}/{info["variant_name"]}'
            folded = key.casefold()
            if folded in destinations:
                errors.append(f'duplicate variation destination Packs/ModSprites/{key} from '
                              f'{destinations[folded]["source_dir"]} and {info["source_dir"]}')
            destinations[folded] = info
        if errors:
            for err in errors:
                print(f'error: {err}', file=sys.stderr)
            return 1

        # Never overwrite unrelated palettes: an existing generated palette
        # must either be byte-identical or be one of ours refreshed with
        # --overwrite. Anything else blocks assembly before staging.
        palette_plan = {}
        for info in validated:
            key = f'{info["character_folder"]}/{info["variant_name"]}'
            palette_dest = palettes_root / info['character_folder'] / info['palette_file']
            generated = info['generated_palette']
            plan = 'generate'
            if palette_dest.exists():
                if palette_dest.is_symlink() or not palette_dest.is_file():
                    errors.append(f'refusing to replace non-regular palette: '
                                  f'UNI2-IM/Palettes/{info["character_folder"]}/{info["palette_file"]}')
                    continue
                existing = palette_dest.read_bytes()
                if existing == generated:
                    plan = 'current'
                elif args.overwrite and is_generated_palette_for(existing, info['variant_name']):
                    plan = 'refresh'
                else:
                    errors.append(
                        f'refusing to overwrite unrelated palette '
                        f'UNI2-IM/Palettes/{info["character_folder"]}/{info["palette_file"]} '
                        f'(remove it or rebuild with --overwrite if it is a previously generated palette)')
                    continue
            palette_plan[key.casefold()] = plan
        if errors:
            for err in errors:
                print(f'error: {err}', file=sys.stderr)
            print(f'assembly aborted: {len(errors)} error(s)', file=sys.stderr)
            return 1

        # Refuse any PNG that would remain under UNI2-IM/Packs/ModSprites or
        # UNI2-IM/Palettes. Existing variation folders replaced with
        # --overwrite are removed before staging, so PNGs inside them are fine.
        for root, label in ((packages_root, 'Packs/ModSprites'), (palettes_root, 'Palettes')):
            for png in find_pngs(root):
                rel = png.relative_to(root).as_posix()
                if label == 'Packs/ModSprites':
                    parts = rel.split('/')
                    key = '/'.join(parts[:2]) if len(parts) >= 3 else ''
                    dest = packages_root / key if key else None
                    if key and key.casefold() in destinations and args.overwrite and \
                            dest is not None and dest.exists():
                        continue
                errors.append(f'refusing PNG output under UNI2-IM/{label}: {rel} '
                              f'(remove it or rebuild the variation with --overwrite)')
        if errors:
            for err in errors:
                print(f'error: {err}', file=sys.stderr)
            print(f'assembly aborted: {len(errors)} error(s)', file=sys.stderr)
            return 1

        addon_dest.mkdir(parents=True, exist_ok=True)
        for item in addon_files:
            shutil.copy2(addon_dir / item['name'], addon_dest / item['name'])
        packages_root.mkdir(parents=True, exist_ok=True)
        palettes_root.mkdir(parents=True, exist_ok=True)

        for info in validated:
            key = f'{info["character_folder"]}/{info["variant_name"]}'
            dest = packages_root / info['character_folder'] / info['variant_name']
            palette_dest = palettes_root / info['character_folder'] / info['palette_file']
            palette_rel = f'UNI2-IM/Palettes/{info["character_folder"]}/{info["palette_file"]}'
            record = {
                'characterId': info['character_id'],
                'characterFolder': info['character_folder'],
                'variantId': info['variant_id'],
                'variantName': info['variant_name'],
                'version': info['version'],
                'manifestFormat': info['manifest_format'],
                'sourceManifestFormat': info.get('source_manifest_format', info['manifest_format']),
                'cgSha256': info['cg_sha256'],
                'assets': [
                    {
                        'target': asset['target'],
                        'path': asset['rel'],
                        'sha256': asset['sha256'],
                        'size': asset['size'],
                    }
                    for asset in info['assets']
                ],
                'editedSprites': info['edited_sprites'],
                'hasPalette': info['has_palette'],
                'paletteSource': info['palette_source'],
                'paletteFile': info['palette_file'],
                'paletteTarget': info['palette_target'],
                'paletteSha256': sha256_bytes(info['generated_palette']),
                'paletteDestination': palette_rel,
                'source': str(info['source_dir']),
                'destination': f'UNI2-IM/Packs/ModSprites/{key}',
            }
            if dest.exists():
                if args.overwrite:
                    copy_package(info['compiled_dir'], dest)
                    record['status'] = 'replaced'
                else:
                    record['status'] = 'skipped-existing'
                    warnings.append(f'variation already staged and skipped (use --overwrite to replace): {key}')
            else:
                copy_package(info['compiled_dir'], dest)
                record['status'] = 'staged'

            plan = palette_plan[key.casefold()]
            if plan == 'current':
                record['paletteStatus'] = 'current'
            else:
                if plan == 'refresh':
                    palette_dest.write_bytes(info['generated_palette'])
                    record['paletteStatus'] = 'replaced'
                else:
                    palette_dest.parent.mkdir(parents=True, exist_ok=True)
                    palette_dest.write_bytes(info['generated_palette'])
                    record['paletteStatus'] = 'generated'
            records.append(record)

        for root, label in ((packages_root, 'Packs/ModSprites'), (palettes_root, 'Palettes')):
            for png in find_pngs(root):
                print(f'error: refusing PNG output under UNI2-IM/{label}: '
                      f'{png.relative_to(out_dir).as_posix()}', file=sys.stderr)
                return 1

    for notice in ('LICENSE', 'THIRD_PARTY_NOTICES.md'):
        src = repo / notice
        if src.is_file():
            shutil.copy2(src, out_dir / notice)

    if not records:
        warnings.append('no variation packages staged; add packages to UNI2-IM/Packs/ModSprites or rebuild with packages in inbox/')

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
            'variations': 'UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/ (manifest format 2)',
            'palettes': 'UNI2-IM/Palettes/<CharacterFolder>/<VariationName>.pal (generated selectable palette)',
            'selection': 'Choose the generated <VariationName>.pal in the in-game palette menu; the add-on bridges it to the matching .cg locally. The Lua window shows status/diagnostics.',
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
    palettes_new = sum(1 for r in records if r['paletteStatus'] == 'generated')
    palettes_replaced = sum(1 for r in records if r['paletteStatus'] == 'replaced')
    palettes_current = sum(1 for r in records if r['paletteStatus'] == 'current')
    print(f'  variations: {staged} staged, {replaced} replaced, {skipped} already present')
    print(f'  palettes: {palettes_new} generated, {palettes_replaced} refreshed, {palettes_current} already current')
    for record in records:
        extra = len(record.get('assets', [])) - 1
        extra_text = f', +{extra} derived csel/ava' if extra > 0 else ''
        print(f'    [{record["status"]}] {record["destination"]} '
              f'(format {record["sourceManifestFormat"]} -> {record["manifestFormat"]}, '
              f'{record["editedSprites"]} sprites{extra_text}) -> [{record["paletteStatus"]}] {record["paletteDestination"]} '
              f'(source: {record["paletteSource"]})')
    for warning in warnings:
        print(f'  warning: {warning}')
    if zip_info:
        print(f'  zip: {zip_info["path"]} ({zip_info["size"]} bytes, sha256 {zip_info["sha256"]})')
    return 0


if __name__ == '__main__':
    sys.exit(main())
