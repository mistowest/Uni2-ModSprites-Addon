---
name: validate-bundle
description: Validate every bundle rule and every sprite in an editable PNG bundle read-only against a project before importing it, and report every issue with exact fields, severity and coordinates.
---

# Validate a sprite bundle

## Objective

Explain and enforce the exact rules an editable sprite bundle must satisfy so that `bundle import` will
accept it without surprises, and inspect every sprite in one read-only pass with `bundle validate` /
`bundle_validate`. The validator reports **all** bundle, manifest, palette and per-sprite issues at once
(not only the first failure), per-sprite measurements and issue codes, without writing project edits,
bundle files or game data.

## Prerequisites

- An existing project for the same character (`chrNNN`) created from a legitimate game/own asset copy, e.g.
  with `project_create` or `game_import_character`.
- The bundle path (directory, `.zip`, `.tar`, `.tar.gz` or `.tgz`) to validate.
- `uni2-sprite` CLI or `uni2-mcp` built/installed from a release.
- An indexed-PNG editor or script that can write 8-bit palette-indexed PNGs (colour type 3, bit depth 8)
  when fixes are needed.

## Knowledge

### What the bundle container may contain

A bundle is a directory or archive with **only** these entries:

| Entry | Required | Rule |
|---|---|---|
| `manifest.json` | yes, at archive root | UTF-8 JSON, max 8 MiB, format `1`, kind `uni2-sprite-bundle` |
| `sprites/NNNN.png` | one per manifest sprite | `NNNN` is the sprite id zero-padded to 4 digits (`sprites/%04d.png`), exactly as listed by the manifest |
| `palette/palette.pal` | only when declared | present and parseable **exactly when** `palette.file` is `palette/palette.pal` |

Any other file is `unexpected_entry` (error), for example `EDIT_REPORT.md`, a stray `sprites/0009.png`
not listed in the manifest, or a `.cg`/`.ha6`/`.pat`. Bundles carry no `.cg`, `.ha6`, `.pat` or other
game binaries.

Archive reader rules (same as import):

- Limits: 10,000 entries, 128 MiB per entry, 512 MiB total uncompressed, 256 MiB archive size.
- No duplicate entry names (case-insensitive), no absolute paths, no `..`, no backslashes, no drive
  prefixes, no symlinks or special files.
- ZIP: stored or raw-deflate entries, standard central directory, valid CRCs, no encryption, no ZIP64, no
  multi-disk; TAR: regular-file ustar entries only (no links); gzip: single member wrapping a TAR with no
  trailing data.
- Any reader/limit failure is reported as `archive_invalid`; the validator then stops (no further manifest
  or sprite checks are possible).

### Manifest rules

`manifest.json` is the one produced by `bundle export`. Validated fields:

- `format` must be the integer `1`; `kind` must be `"uni2-sprite-bundle"`.
- `character.id` must be canonical lowercase `chrNNN`; it must equal the project character id
  (`character_mismatch` otherwise). Character `name`/`folder` are metadata only.
- `palette.file` must be empty or exactly `"palette/palette.pal"`. If `palette.custom` is true, a file must
  be declared (`palette_declaration`). A declared palette file must exist (`palette_missing`) and parse as a
  `.pal` (`palette_invalid`); an undeclared `palette/palette.pal` is `palette_unexpected`.
- `sprites` must be a non-empty array (`no_sprites`). Each entry needs:
  - unique non-negative integer `id` within the project image count (`sprite_id_out_of_range`);
  - `file` exactly `sprites/%04d.png` matching the id; safe relative path; no duplicate file names;
  - positive integer `width` and `height` equal to the project sprite's dimensions
    (`dimensions_project_mismatch`);
  - `name`, `modified` metadata; `size` and `sha256` (64 lowercase hex characters) are checked for warnings.
- `size` and `sha256` mismatches are **warnings** (`manifest_size_mismatch`, `manifest_hash_mismatch`), not
  errors: import ignores manifest `size` and still accepts a PNG whose current hash differs from the
  manifest (for example after external editing). They do not make the bundle invalid.

### Palette pre-pass

Before RGBA mapping, the validator runs the same palette resolution as `bundle import`:

- A valid declared `palette/palette.pal` is authoritative. Every 8-bit indexed PNG must match it at all used
  palette indices `1..255`; otherwise the sprite gets `palette_mismatch`. Index 0 and unused indices are
  ignored.
- Without a declaration, the project's active palette is the baseline. If the project still uses the stock
  palette, PLTE differences at used indices `1..255` are captured and must be identical across all sprites;
  conflicting sprites get `palette_inconsistent` (or `palette_mismatch` when the project already has a custom
  palette).
- RGBA diagnostics and acceptance map colours against the declared palette when valid, otherwise the captured
  palette for a stock project, otherwise the project active palette. RGBA itself never adds palette entries.

### Per-sprite PNG rules

Every listed sprite is checked independently; all errors for that sprite are collected:

1. **Presence**: the declared entry must exist (`missing_file`; the sprite then stops further checks).
2. **Project sprite**: the id must exist, be editable (`sprite_not_editable`) and have the same dimensions as
   the manifest and PNG. Non-editable project sprites (for example an unsupported image encoding or
   `copyFlag != 0`) cannot be imported.
3. **PNG structure**: valid PNG signature/chunks/header (`png_invalid`), decodable pixels
   (`png_decode_failed`), and header dimensions equal to the manifest dimensions
   (`dimensions_manifest_mismatch`).
4. **Indexed format**: by default the PNG must be **colour type 3, bit depth 8** (8-bit palette-indexed).
   Any other PNG (RGBA, RGB, grayscale, 16-bit, etc.) is `not_indexed` unless `accept_rgba` / `--accept-rgba`
   is enabled. The bundled PNG should keep its palette table; importing only uses palette indices.
5. **RGBA diagnostics** (computed for non-indexed PNGs even without `accept_rgba`, and the basis of strict
   RGBA acceptance):
   - alpha `0` → transparent index `0` (RGB ignored);
   - alpha `1..254` → rejected as `rgba_semi_transparent` (count and up to 8 first `(x,y)` coordinates);
   - alpha `255` → RGB must match **exactly one** active palette index among indices `1..255` (index 0 is
     transparent and is not matched by RGB). Duplicate palette colours make a match ambiguous
     (`rgba_ambiguous_colours`, samples show `(R,G,B)->[indices]`). Colours absent from the palette are
     `rgba_unmatched_colours`, with pixel count, distinct-colour count and RGB samples.
   - When colours map exactly and unambiguously, the sprite decoded from RGBA is still checked for spans and
     writeability, and `mapped_from_rgba` is true only if `accept_rgba` was enabled; otherwise `not_indexed`
     still makes it an error.
6. **Alignment spans**: pixels outside the image's stored alignment rectangles have no storage in `.cg` and
   are implicitly transparent. Every non-zero index there is `outside_alignment_span` with the count and up
   to 8 first `(x,y)` coordinates. Those pixels must be index `0` (transparent). Dimensions and spans cannot
   be changed.
7. **`.cg` write probe**: the decoded pixels are written with `CgFile::writeImage` on a **copy** of the
   project `.cg`; success sets `representable=true`. A failure with no outside-span pixels is
   `write_probe_failed`. The project `.cg` itself is never modified.
8. **Original comparison**: the original pixels are read from the project `.cg` (failure is
   `original_read_failed`) and `changed_pixels` counts indices differing from the original (0 means the
   sprite equals the original and import would revert an existing edit for it).

### Reported issues and severities

Bundle-level issues (`issues`; `scope` is `bundle`, `manifest` or `palette`):

| Code | Severity | Meaning |
|---|---|---|
| `archive_invalid` | error | Archive/directory cannot be read safely (limits, CRC, encryption, unsupported compression, symlink, unsafe path, etc.) |
| `duplicate_entry` | error | Two entries share a name (case-insensitive) |
| `manifest_missing` | error | No `manifest.json` at the archive root |
| `manifest_invalid` | error | Manifest JSON/schema/invariants invalid (message names the field) |
| `character_mismatch` | error | Manifest character id differs from the project |
| `no_sprites` | error | Manifest lists zero sprites |
| `palette_declaration` | error | `palette.custom=true` without `palette.file` |
| `palette_missing` | error | Declared palette file absent |
| `palette_invalid` | error | Declared palette file cannot be parsed |
| `palette_unexpected` | error | `palette/palette.pal` present but not declared |
| `unexpected_entry` | error | Any entry outside `manifest.json`, declared sprites and declared palette |

Per-sprite issues (in each `sprites[i].issues`, with `scope` `"sprite"` and `spriteId`/`sprite_id`):

| Code | Severity | Meaning / fix |
|---|---|---|
| `sprite_id_out_of_range` | error | Id is negative or ≥ project image count; use ids from this project |
| `sprite_not_editable` | error | Project sprite cannot be edited (unsupported encoding); export this sprite from an editable project |
| `dimensions_project_mismatch` | error | Manifest width/height differ from the project sprite; re-export from the project |
| `dimensions_manifest_mismatch` | error | PNG header width/height differ from manifest; re-export/downscale not allowed |
| `missing_file` | error | Declared PNG entry absent from the bundle |
| `png_invalid` | error | Not a valid PNG (signature/chunks/header) |
| `png_decode_failed` | error | PNG pixels cannot be decoded or grid does not match header |
| `not_indexed` | error | Not colour type 3 / bit depth 8; convert to 8-bit palette-indexed PNG (no dithering/re-quantisation) |
| `rgba_semi_transparent` | error | Alpha 1..254 pixels; use binary alpha (0 or 255) |
| `rgba_unmatched_colours` | error | Opaque RGB colours missing from the active palette; recolour to palette entries or use indexed PNG |
| `rgba_ambiguous_colours` | error | Opaque RGB colours matching multiple palette indices; use an indexed PNG to pick the exact index |
| `palette_mismatch` | error | Indexed PNG PLTE colours differ from the declared `palette/palette.pal` or from the project custom palette at a used index; re-export with that palette or include the right palette file |
| `palette_inconsistent` | error | Two indexed PNGs disagree at a used palette index while the project palette is stock; make all sprites share one palette or declare `palette/palette.pal` |
| `outside_alignment_span` | error | Non-zero pixel outside stored spans; clear those pixels to index 0 |
| `write_probe_failed` | error | `CgFile::writeImage` failed on a copy of the project `.cg` (see message) |
| `original_read_failed` | error | Original pixels cannot be read from the project `.cg` or pixel count differs |
| `manifest_size_mismatch` | warning | File byte size differs from manifest `size` (import ignores size) |
| `manifest_hash_mismatch` | warning | File SHA-256 differs from manifest `sha256` (PNG edited after export; import still accepts it) |

`valid` is true only when `errorCount == 0`; warnings do not invalidate the bundle or a sprite. A sprite's
`valid` is true when it has no `error`-severity issue. Counts cover both bundle-level and per-sprite issues.

### Per-sprite report fields

Each `sprites[i]` record contains every measurement even when another check fails:

| CLI JSON (camelCase) | MCP JSON (snake_case) | Meaning |
|---|---|---|
| `id`, `name`, `file` | `id`, `name`, `file` | Manifest sprite identity |
| `present` | `present` | Declared file exists in the bundle |
| `projectSpriteFound` | `project_sprite_found` | Id exists in the project |
| `manifestWidth`, `manifestHeight` | `manifest_width`, `manifest_height` | Manifest dimensions |
| `actualWidth`, `actualHeight` | `actual_width`, `actual_height` | PNG header dimensions |
| `projectWidth`, `projectHeight` | `project_width`, `project_height` | Project sprite dimensions |
| `colorType`, `bitDepth` | `color_type`, `bit_depth` | PNG IHDR values (`3`/`8` for indexed) |
| `indexed` | `indexed` | Colour type 3 and bit depth 8 |
| `mappedFromRgba` | `mapped_from_rgba` | Decoded via exact RGBA mapping (only with `accept_rgba`) |
| `sizeMatches`, `hashMatches` | `size_matches`, `hash_matches` | Manifest size/SHA-256 comparison |
| `pixelCount` | `pixel_count` | Decoded pixel count |
| `changedPixels` | `changed_pixels` | Pixels differing from original `.cg` |
| `outsideSpanNonZero` | `outside_span_nonzero` | Non-zero pixels outside alignment spans |
| `semiTransparentPixels` | `semi_transparent_pixels` | RGBA pixels with alpha 1..254 |
| `unmatchedColors`, `unmatchedPixels` | `unmatched_colors`, `unmatched_pixels` | Distinct colours / pixels missing from palette |
| `ambiguousColors`, `ambiguousPixels` | `ambiguous_colors`, `ambiguous_pixels` | Distinct colours / pixels matching several indices |
| `representable` | `representable` | `writeImage` probe succeeded on the `.cg` copy |
| `valid`, `issues[]` | `valid`, `issues[]` | No error issues; all sprite issues |

An issue object has `code`, `severity`, `scope`, `spriteId`/`sprite_id` (`-1` for bundle-level), `file` and
`message`. Bundle-level validation also returns `valid`, `characterId`/`character_id`,
`projectCharacterId`/`project_character_id`, `acceptRgba`/`accept_rgba`, `errorCount`/`error_count`,
`warningCount`/`warning_count`, `spriteCount`/`sprite_count`, `validSpriteCount`/`valid_sprite_count`,
`invalidSpriteCount`/`invalid_sprite_count` and `writesPerformed`/`writes_performed` (always `false`).

The full rules live in [BUNDLE_TRANSFER.md](../../../docs/BUNDLE_TRANSFER.md) and fact
`workflow-bundle-validation`.

## MCP Tools

- `bundle_validate` — read-only full validation against a project; returns every bundle/sprite issue and
  per-sprite fields, `writes_performed=false`
- `bundle_export` — create a clean bundle from the project (safe baseline)
- `bundle_inspect` — quick structural inspection and manifest hash warnings
- `bundle_import` — dry-run then transactional import after validation passes
- `project_integrity`, `sprite_compare` — verify project state and review changed sprites
- `reconstruct_verify` — confirm the `.cg` round-trip after importing
- `variation_validate` — validate the Type B package built from the project afterwards

## Procedure

1. Export a clean baseline bundle from the project (`bundle_export`) or locate the existing bundle to check.
2. Run `bundle_validate` with `project_dir`, `bundle_path` and `format` only if the extension is ambiguous.
   Keep `accept_rgba=false` for strict indexed validation. Read `valid`, `error_count`, `warning_count`,
   `valid_sprite_count`/`invalid_sprite_count`, bundle-level `issues`, then inspect **every** `sprites[i]`
   with `valid=false` and its `issues[]` (codes, messages, sample colours/coordinates).
3. Fix issues by category, never by bypassing the validator:
   - unexpected/duplicate entries or missing manifest: rebuild the archive from the exported bundle
     directory, removing extra files such as reports or stray PNGs;
   - manifest/character/palette problems: re-export from the matching project or correct the manifest
     with `bundle export`; for `palette_mismatch` / `palette_inconsistent`, re-export the sprites with one
     consistent palette or include the matching `palette/palette.pal`;
   - `not_indexed` / RGBA diagnostics: convert the PNG to 8-bit palette-indexed (or, if the exact mapping is
     intentional, recolour opaque RGB pixels to unique palette colours and clear semi-transparent alpha);
   - `outside_alignment_span`: set the reported `(x,y)` pixels to index 0 and keep art inside spans;
   - dimension/id issues: do not resize; re-export the exact project sprite id and dimensions;
   - warnings (`manifest_size_mismatch`, `manifest_hash_mismatch`): expected after external editing; keep or
     refresh the manifest if a clean hash is desired (import accepts the PNG either way).
4. Re-run `bundle_validate` until `valid=true`. Use `--accept-rgba` / `accept_rgba=true` only when the RGBA
   diagnostics show no semi-transparent, unmatched or ambiguous pixels and the user explicitly accepts
   that conversion path; otherwise prefer an indexed PNG.
5. Run `bundle_import` with `dry_run=true`, review `edited_ids`, `reverted_ids`, `unchanged_ids`,
   `changed_pixels`, `palette_applied` and overwrite guards, then run the real import with explicit
   authorization if needed. A declared or captured palette switches the project palette when
   `palette_applied=true`.
6. Verify the project with `project_integrity`, `sprite_compare` and `reconstruct_verify`, then build and
   validate the Type B package (`variation_validate`) if applicable.

## Examples

CLI (human-readable; exit code 0 when valid, 1 when invalid or on operational errors):

```bash
uni2-sprite bundle validate --project /work/character \
  --bundle /work/bundle.zip --format zip
uni2-sprite bundle validate --project /work/character \
  --bundle /work/bundle.zip --json
uni2-sprite bundle validate --project /work/character \
  --bundle /work/rgba-bundle.zip --accept-rgba --json
```

CLI JSON output shape (camelCase, `writesPerformed` always false):

```json
{
  "ok": false,
  "valid": false,
  "path": "/work/bundle.zip",
  "format": "zip",
  "characterId": "chr000",
  "projectCharacterId": "chr000",
  "acceptRgba": false,
  "errorCount": 1,
  "warningCount": 1,
  "spriteCount": 1,
  "validSpriteCount": 0,
  "invalidSpriteCount": 1,
  "issues": [],
  "sprites": [
    {
      "id": 0,
      "name": "000_idle_a.bmp",
      "file": "sprites/0000.png",
      "present": true,
      "projectSpriteFound": true,
      "manifestWidth": 64,
      "manifestHeight": 64,
      "actualWidth": 64,
      "actualHeight": 64,
      "projectWidth": 64,
      "projectHeight": 64,
      "colorType": 3,
      "bitDepth": 8,
      "indexed": true,
      "mappedFromRgba": false,
      "sizeMatches": true,
      "hashMatches": false,
      "pixelCount": 4096,
      "changedPixels": 12,
      "outsideSpanNonZero": 0,
      "semiTransparentPixels": 0,
      "unmatchedColors": 0,
      "unmatchedPixels": 0,
      "ambiguousColors": 0,
      "ambiguousPixels": 0,
      "representable": true,
      "valid": true,
      "issues": [
        {
          "code": "manifest_hash_mismatch",
          "severity": "warning",
          "scope": "sprite",
          "spriteId": 0,
          "file": "sprites/0000.png",
          "message": "file sha256 ... differs from manifest sha256 ..."
        }
      ]
    }
  ],
  "writesPerformed": false
}
```

MCP:

```json
{"name": "bundle_validate", "arguments": {"project_dir": "/work/character",
  "bundle_path": "/work/bundle.zip", "format": "zip"}}
```

```json
{"name": "bundle_validate", "arguments": {"project_dir": "/work/character",
  "bundle_path": "/work/rgba-bundle.zip", "accept_rgba": true}}
```

An invalid bundle returns a normal tool result with `ok=true`, `valid=false`,
`writes_performed=false` and every issue; only operational errors (missing path, unknown format, bad
project) return `isError: true`.

## Cautions

- Do not weaken or bypass validation by editing archives manually, renaming extra files or changing ids to
  skip checks; fix the PNG/manifest at the source and re-export.
- `outside_alignment_span` errors cannot be fixed by resizing: spans and dimensions are fixed for the
  stock `.cg`; paint only inside the stored alignment rectangles.
- `--accept-rgba` / `accept_rgba=true` is not a general fix for RGBA art: semi-transparent pixels and
  colours missing from or duplicated in the palette remain errors. RGBA is mapped against the declared
  palette or the palette captured from indexed sprites; RGBA itself never adds palette entries. Prefer indexed
  PNGs.
- Manifest hash/size warnings are informational after external edits; import accepts the PNG, but use
  `dry_run=true` and review `changed_pixels` before applying.
- The validator is read-only: `writesPerformed`/`writes_performed` is always false, and no project edit,
  bundle file or game file is written. Import remains the only write step and keeps its overwrite guards.

## Limitations

- Validation is against one project and its `.cg`; it cannot validate sprites that have no editable entry
  in that project, and it does not validate Type B packages (use `variation_validate` for those).
- Indexed PNG PLTE tables are compared at used indices `1..255` against the declared palette, the captured
  sprite palette or the project custom palette, but the `.cg` embedded palette is not used for rendering (the
  game uses `chrNNN.pal`); only palette *indices* are imported, so use an indexed editor that preserves or
  deliberately remaps indices and ship `palette.pal` when a custom palette is required.
- Archives are parsed in memory within the documented limits; unsupported ZIP/TAR/gzip features are
  reported as `archive_invalid` rather than repaired.
- Cross-checking pixels is index-based (`changed_pixels`) and read-only (`writeImage` runs on a copy).
- This validates files, not the running game: in-game appearance/selection is **not verified** (status
  *Under investigation*). See [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md).

## Error Handling

- Operational failures (`bundle does not exist`, `cannot infer bundle format`, `unknown bundle format`,
  unreadable/invalid project) return an error (`isError: true` in MCP) instead of a report; fix the path or
  pass `--format`/`format` (`directory`, `zip`, `tar`, `tar.gz`/`tgz`).
- `archive_invalid`: the archive is corrupt or uses forbidden features; re-create it with
  `bundle export` or a standard zip/tar tool from an already validated directory bundle.
- `manifest_invalid`: read the message field name and re-export; do not hand-edit hashes to silence
  warnings (warnings are allowed).
- For `rgba_unmatched_colours` / `rgba_ambiguous_colours`, the message lists sample RGB values and, for
  ambiguity, the candidate palette indices; use an indexed PNG or recolour to one existing unique index.
- For `outside_alignment_span`, the message lists the count and first coordinates; clear those pixels to
  transparent index 0 and re-validate.
- A failed `bundle_import` after a valid report means an overwrite guard or project change intervened;
  review the dry-run and confirm flags rather than forcing blindly.

## Validation

- `bundle_validate` returns `valid=true`, `error_count=0` and `invalid_sprite_count=0` (warnings allowed)
  for the final bundle, with `writes_performed=false`.
- Every previously reported sprite has `valid=true` in the per-sprite list; no issue has severity `error`.
- `bundle_inspect` succeeds; `bundle_import` dry-run previews only expected actions; after import
  `project_integrity` passes and `reconstruct_verify` reports a stable round-trip.
- In-game status remains *Under investigation* until a manual in-game test is recorded.

## References

- [BUNDLE_TRANSFER.md](../../../docs/BUNDLE_TRANSFER.md)
- [MCP_TOOLS_REFERENCE.md](../../../docs/MCP_TOOLS_REFERENCE.md)
- [SKILLS_GUIDE.md](../../../docs/SKILLS_GUIDE.md)
- [SPRITE_RECONSTRUCTION.md](../../../docs/SPRITE_RECONSTRUCTION.md)
- [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md)
