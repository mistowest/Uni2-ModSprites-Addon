# Bundle Transfer and Game Import

`Uni2-ModSprites-Addon` can import character files directly from a local UNI2 installation and move editable
sprites between machines as a directory or archive **bundle**. Bundles contain only indexed PNG sprites,
metadata and an optional palette; they never contain `.cg`, `.ha6`, `.pat` or other game binaries.

## Import a character directly from the game folder

`uni2-sprite game list --root <GAME_DIR>` / MCP `game_list_characters` performs read-only discovery under:

- `<root>/chrNNN` and `<root>/data/chrNNN` (`data`)
- `<root>/UNI2-IM/Packs/*/data/chrNNN` (`pack:<name>`)

A `<root>` pointing at the game folder, the `UNI2-IM` folder, `Packs/`, a `data/` folder or a direct
`chrNNN` folder is accepted. Only folders containing `chrNNN.cg` are reported; optional `.pal`, `.pat` and
`.ha6` files are listed with availability flags and may be absent.

`uni2-sprite game import --root <GAME_DIR> --character chrNNN --out <PROJECT_DIR>` / MCP
`game_import_character` creates a normal project by copying the selected candidate's files (without modifying
the game folder), optionally applies `--palette FILE.pal` / `palette_path`, and extracts sprites unless
`--no-extract` / `extract=false` is passed.

- `--source` / `source` selects a candidate by label (`data`, `pack:<name>`, `custom`), by
  relative path seen in the listing or by absolute folder path. Without it, the `data` candidate is preferred,
  otherwise the first candidate in sorted order.
- The project folder must be new/empty and outside the game root, any `data/chrNNN` folder and `UNI2-IM/`.
  The tools refuse project locations inside those paths.
- The import report records the selected source, file availability, `.cg` size/hash (when hashes are requested
  in the listing), sprite counts and extraction counts; game data is never written.

## Editable sprite bundles

`uni2-sprite bundle export` / MCP `bundle_export` writes all editable sprites, selected `--id` /
`sprite_ids` or only modified sprites (`--modified` / `only_modified=true`) as:

```
manifest.json
sprites/0000.png       8-bit indexed PNG per exported sprite (id padded to 4 digits)
sprites/0001.png
palette/palette.pal    optional custom project palette (disable with --no-palette / include_palette=false)
```

The container format is chosen by `--format` / `format` or inferred from the output path:

| Format | CLI value | Typical path | Notes |
|---|---|---|---|
| Directory | `directory` (alias `dir`, `folder`) | `<dir>` | Stored as separate files |
| ZIP archive | `zip` | `<file>.zip` | Stored or raw-deflated entries, standard central directory |
| TAR archive | `tar` | `<file>.tar` | ustar headers, regular files only |
| Gzip-compressed TAR | `tar.gz` (aliases `tgz`, `gzip`) | `<file>.tar.gz`, `<file>.tgz` | Single-member gzip wrapping a TAR archive |

Bundle export refuses output paths inside the game folder or the project's `original/` folder. Existing
files and non-empty directories require `--force` / `overwrite=true` (MCP also requires
`confirm_overwrite=true`). A non-empty directory without `manifest.json` is never overwritten, even with force.
Exporting a subset that contains no sprites is an error.

### Manifest

`manifest.json` is UTF-8 JSON with format `1` and kind `uni2-sprite-bundle`:

```json
{
  "format": 1,
  "kind": "uni2-sprite-bundle",
  "generator": "Uni2-ModSprites-Addon 0.2.0",
  "character": { "id": "chr000", "name": "Hyde", "folder": "Hyde" },
  "project": "My Project",
  "source": { "cgSha256": "<original .cg sha256>" },
  "palette": { "custom": false, "name": "", "file": "" },
  "sprites": [
    {
      "id": 0,
      "name": "000_idle_a.bmp",
      "width": 8,
      "height": 8,
      "modified": true,
      "file": "sprites/0000.png",
      "size": 887,
      "sha256": "<png sha256>"
    }
  ],
  "safety": {
    "gameplayDataModified": false,
    "ha6Modified": false,
    "patModified": false,
    "containsGameArchives": false
  }
}
```

The manifest carries only character identity, PNG hashes/sizes/dimensions and palette metadata. It never lists
`.cg`, `.ha6` or `.pat` payloads.

### Inspect and re-import a bundle

`uni2-sprite bundle inspect --bundle <PATH> [--format F]` / MCP `bundle_inspect` is read-only. It validates
the container, manifest, paths, PNG structure and optional palette, then reports format, sprite entries,
entry summary hashes, whether the palette is included, any warnings, and `modified_since_export` when a
sprite's current SHA-256 differs from `manifest.json` (for example after editing the PNG externally).

`uni2-sprite bundle import --project <DIR> --bundle <PATH>` / MCP `bundle_import` re-imports edited PNGs into
an existing project with the same character id:

1. Every archive entry is parsed and bounded in memory first: safe relative paths, no duplicates, no
   encrypted entries, no symlinks, no unsupported compression, no ZIP64, valid CRCs, single-member gzip
   without trailing data, manifest-declared files only, valid optional palette.
2. Character id in the manifest must match the project; every listed sprite id must be editable in the project
   and have matching dimensions.
3. Palette pre-pass before pixel mapping: a declared `palette/palette.pal` is authoritative. Without a declared
   palette, indexed PNG PLTE values at used indices are compared with the project palette; when the project
   palette is stock, consistent differences are captured as the target palette, while disagreements across
   sprites (or any difference when the project already has a custom palette) are rejected as
   `palette_inconsistent` / `palette_mismatch`. Index `0` and unused indices are ignored.
4. Each PNG is decoded (8-bit indexed by default; RGBA is accepted only with `--accept-rgba` /
   `accept_rgba=true` and an exact lossless mapping against the target palette, declared or captured) and probed
   through the `.cg` writer before any edit is recorded. Indexed PNGs whose used PLTE entries disagree with a
   declared palette are rejected as `palette_mismatch`.
5. Changed PNGs become saved edits; PNGs equal to the original revert an existing saved edit; PNGs equal to the
   current working sprite are unchanged. PNGs not listed in the bundle are left untouched.
6. If importing would replace or remove an existing saved edit, the command is refused unless `--force` (CLI)
   or both `allow_overwrite=true` and `confirm_overwrite=true` (MCP) are supplied. `--dry-run` / `dry_run=true`
   validates and reports the planned counts without writing (palette capture is in-memory only).
7. Writes use a backup/rollback path: a failure while writing an edit, removing an edit, updating
   `edits/edits.json` or applying the palette restores the previous files and palette. A declared or captured
   target palette different from the project palette is applied at the end (`paletteApplied` / MCP
   `palette_applied`; normalized edited PNGs carry the target palette).
8. Manifest hash mismatches produce warnings in `bundle_inspect`; they do not reject an otherwise valid PNG.
   A carried `palette/palette.pal` is validated, reported (`palette_included` / `palette_present`) and used as
   the target palette.

### Safety limits

- Archives and directory bundles are limited to 10,000 entries, 128 MiB per entry, 512 MiB total uncompressed
  size and 256 MiB archive size; manifest JSON is limited to 8 MiB.
- TAR/Directory readers reject absolute paths, `..`, backslashes, drive prefixes, symlinks and special files;
  readers allow only the files declared by the manifest (`manifest.json`, `sprites/NNNN.png`,
  `palette/palette.pal`).
- Bundle import never writes game data, `.ha6` or `.pat`, never creates projects and never changes originals.

## Validate a bundle before importing

`uni2-sprite bundle validate --project <DIR> --bundle <PATH> [--format F] [--accept-rgba] [--json]` / MCP
`bundle_validate` (`project_dir`, `bundle_path`, optional `format`, `accept_rgba`) checks a bundle against an
existing project **read-only** and reports **every** issue instead of stopping at the first failure.
`writesPerformed` / `writes_performed` is always `false`: it never edits the project, the bundle, `original/` or
game files.

The validator applies the same rules as `bundle import`; a bundle with `valid=true` (`errorCount=0`) and no
invalid sprites is accepted by import (warnings do not block import). Rules and issue codes:

| Scope | Requirement | Issue code(s) |
|---|---|---|
| Container | Directory or `.zip`/`.tar`/`.tar.gz`/`.tgz` archive readable within the safety limits; only `manifest.json` at the root, declared `sprites/NNNN.png` files and a declared optional `palette/palette.pal`; no duplicates, traversal, absolute paths, symlinks, encryption, unsupported compression, ZIP64, bad CRCs or multi-member/trailing gzip | `archive_invalid`, `duplicate_entry`, `unexpected_entry` |
| Manifest | UTF-8 JSON up to 8 MiB, `format` = `1`, `kind` = `uni2-sprite-bundle`; `character.id` canonical lowercase `chrNNN` equal to the project character id; non-empty `sprites` array | `manifest_missing`, `manifest_invalid`, `character_mismatch`, `no_sprites` |
| Palette | `palette.file` empty or exactly `palette/palette.pal`; `palette.custom=true` requires a file; a declared file must exist and parse as `.pal`; an undeclared `palette/palette.pal` is rejected. A declared file is authoritative; otherwise consistent used-index PLTE differences are captured when the project palette is stock | `palette_declaration`, `palette_missing`, `palette_invalid`, `palette_unexpected` |
| Palette consistency | Indexed PNG PLTE values at used indices `1..255` must match the declared palette, or agree with each other and (for stock projects) be capturable; index `0` and unused indices are ignored | `palette_mismatch`, `palette_inconsistent` |
| Sprite entry | Unique non-negative integer id of an editable project sprite; `file` exactly `sprites/%04d.png` for that id; positive manifest `width`/`height` equal to the project sprite and to the PNG header | `sprite_id_out_of_range`, `sprite_not_editable`, `dimensions_project_mismatch`, `dimensions_manifest_mismatch`, `missing_file` |
| PNG pixels | Valid decodable PNG; **8-bit palette-indexed** (colour type 3, bit depth 8) unless `--accept-rgba` / `accept_rgba=true` is set; only palette *indices* are imported | `png_invalid`, `png_decode_failed`, `not_indexed` |
| RGBA only | Alpha `0` is transparent index `0`; alpha `1..254` is rejected; opaque alpha `255` RGB must match **exactly one** index among `1..255` of the target palette (declared or captured, else the project palette; index 0 is transparency and is never matched). Diagnostics (distinct-colour/pixel counts and sample RGB / coordinates) are always computed for non-indexed PNGs; exact mapping succeeds only with `accept_rgba` | `rgba_semi_transparent`, `rgba_unmatched_colours`, `rgba_ambiguous_colours` |
| Alignment spans | Every non-zero pixel must lie inside a stored alignment rectangle of that image in the project `.cg`; pixels outside spans are implicitly transparent (index 0). Dimensions and spans cannot change | `outside_alignment_span` |
| `.cg` probe and original | Decoded pixels are written to a **copy** of the project `.cg` with `CgFile::writeImage` (`representable=true` on success); original pixels are read only to compute `changed_pixels` (0 means the sprite equals the original and import would revert an edit) | `write_probe_failed`, `original_read_failed` |
| Manifest size/hash | File byte size and SHA-256 are compared with the manifest and reported as **warnings** only; import ignores manifest `size` and accepts externally edited PNGs | `manifest_size_mismatch`, `manifest_hash_mismatch` |

Each issue has `code`, `severity` (`error` or `warning`), `scope` (`bundle`, `manifest`, `palette` or `sprite`),
`spriteId`/`sprite_id` (`-1` for bundle-level issues), `file` and `message`. Structural failures stop early with
one issue (`archive_invalid`; otherwise `manifest_missing`; otherwise `manifest_invalid`); all other bundle and
sprite rules are checked and every issue is collected. `valid` is true only when `errorCount == 0`; a sprite's
`valid` is true when it has no error issue, and the bundle counts cover bundle-level and per-sprite issues.

The result contains one record per manifest sprite with every measurement, even if another check failed: `id`,
`name`, `file`, `present`, `projectSpriteFound`, `manifestWidth`/`manifestHeight`, `actualWidth`/`actualHeight`,
`projectWidth`/`projectHeight`, `colorType`, `bitDepth`, `indexed`, `mappedFromRgba`, `sizeMatches`,
`hashMatches`, `pixelCount`, `changedPixels`, `outsideSpanNonZero`, `semiTransparentPixels`, `unmatchedColors`,
`unmatchedPixels`, `ambiguousColors`, `ambiguousPixels`, `representable`, `valid` and `issues[]` (MCP uses
`snake_case`, e.g. `project_sprite_found`, `outside_span_nonzero`, `mapped_from_rgba`). Bundle-level fields are
`valid`, `characterId`/`character_id`, `projectCharacterId`/`project_character_id`, `acceptRgba`/`accept_rgba`,
`errorCount`/`error_count`, `warningCount`/`warning_count`, `spriteCount`/`sprite_count`,
`validSpriteCount`/`valid_sprite_count`, `invalidSpriteCount`/`invalid_sprite_count`, `issues[]` and
`writesPerformed`/`writes_performed` (`false`).

CLI exits `0` when valid and `1` when invalid (or on operational errors such as a missing path, unreadable
project or unknown format, which return `{ "ok": false, "error": ... }`); in JSON output `ok` mirrors `valid`.
MCP returns a normal result with `ok=true` and `valid=false` for an invalid bundle (operational errors return
`isError: true`). The complete per-sprite rule and issue-code reference is in the `validate-bundle` Skill
(`skills/workflows/validate-bundle/SKILL.md`).

## CLI and MCP summary

| Action | CLI | MCP |
|---|---|---|
| List characters in a game folder | `uni2-sprite game list --root DIR [--hashes]` | `game_list_characters` |
| Create a project from game files | `uni2-sprite game import --root DIR --character chrNNN --out PROJECT` | `game_import_character` |
| Export an editable bundle | `uni2-sprite bundle export --project PROJECT --out PATH [--format F] [--id N ...] [--modified] [--no-palette] [--force]` | `bundle_export` |
| Validate a bundle read-only | `uni2-sprite bundle validate --project PROJECT --bundle PATH [--format F] [--accept-rgba] [--json]` | `bundle_validate` |
| Inspect a bundle | `uni2-sprite bundle inspect --bundle PATH [--format F]` | `bundle_inspect` |
| Import a bundle into a project | `uni2-sprite bundle import --project PROJECT --bundle PATH [--format F] [--accept-rgba] [--dry-run] [--force]` | `bundle_import` |

## Examples

```bash
# Discover and import directly from a game installation (game files are read-only)
uni2-sprite game list --root "/games/UNI2" --hashes
uni2-sprite game import --root "/games/UNI2" --character chr000 --out /work/character

# Export, edit elsewhere, validate, inspect and re-import
uni2-sprite bundle export --project /work/character --out /work/character-bundle.zip --format zip
uni2-sprite bundle validate --project /work/character --bundle /work/character-bundle.zip --format zip
uni2-sprite bundle validate --project /work/character --bundle /work/character-bundle.zip --json
uni2-sprite bundle inspect --bundle /work/character-bundle.zip
uni2-sprite bundle import --project /work/character --bundle /work/character-bundle.zip --dry-run
uni2-sprite bundle import --project /work/character --bundle /work/character-bundle.zip

# Inspect RGBA diagnostics before deciding whether exact RGBA mapping is acceptable
uni2-sprite bundle validate --project /work/character --bundle /work/rgba-bundle.zip --accept-rgba --json
```

```json
{"name": "bundle_export", "arguments": {"project_dir": "/work/character",
  "output_path": "/work/character-bundle.tar.gz"}}
```

```json
{"name": "bundle_validate", "arguments": {"project_dir": "/work/character",
  "bundle_path": "/work/character-bundle.tar.gz", "format": "tar.gz"}}
```

```json
{"name": "bundle_import", "arguments": {"project_dir": "/work/character",
  "bundle_path": "/work/character-bundle.tar.gz", "dry_run": true}}
```

## Limitations

- Bundles carry only editable 8bpp typeId 0 sprites as indexed PNGs; dimensions and stored alignment spans
  still cannot change. Non-indexed PNGs are rejected unless exact RGBA mapping is explicitly allowed.
- ZIP archives are not ZIP64, encrypted or multi-disk; TAR archives are regular-file ustar entries without
  hardlinks/symlinks; gzip must be a single member without trailing bytes.
- Bundle import may switch the project palette once (declared file or consistently captured PLTE differences on
  a stock project); conflicting palettes across sprites are rejected rather than partially imported. Only indices
  are imported, so an externally recoloured PNG still relies on its PLTE/target palette. Exported palettes are
  optional (`--no-palette` / `include_palette=false`).
- `bundle validate` / `bundle_validate` is read-only and validates against one project's `.cg`; it reports
  per-sprite measurements and all issues but does not render or load sprites in the game. A valid report is not
  in-game validation (**Under investigation**; see [MOD_BUILDING.md](MOD_BUILDING.md) and the
  `validate-bundle` Skill).
- Discovery scans the documented folder layout; it does not unpack arbitrary game archives. Imported sprites
  are still subject to the same in-game validation limitation as the rest of the pipeline (in-game rendering is
  **Under investigation**; see [MOD_BUILDING.md](MOD_BUILDING.md)).
