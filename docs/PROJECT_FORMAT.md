# Project Format

A Uni2-ModSprites-Addon project is a self-contained directory holding original files, extraction output, edits
and an optional custom palette. Nothing outside the project folder is modified by editing operations.

```
<project>/
  project.json
  original/
    chrNNN.cg            required
    chrNNN.pal           optional (stock palette)
    chrNNN.pat           optional (read-only animation/atlas data)
    chrNNN.ha6           optional (read-only animation sequences)
  extracted/
    catalog.json
    sprites/NNNN.png     8-bit indexed PNG, one per supported .cg image
    metadata/NNNN.json   per-sprite metadata and animation uses
  edits/
    edits.json           index of saved edits (optional; created on first save)
    sprites/NNNN.png     edited indexed PNGs (only modified sprites)
  palette/
    palette.pal          optional custom UNI2-IM palette (1024-byte row)
  automation/            optional Lua scripts (never required by the tool)
```

Paths are fixed; tools compute them relative to the project root, so a project can be moved or copied.

## `project.json`

Written with format 1, generator `Uni2-ModSprites-Addon 0.1.0`. Important fields:

| Field | Meaning |
|---|---|
| `format` | project format version (`1`) |
| `generator` | tool name and version that wrote the file |
| `name` | user-visible project name |
| `character.id` / `character.number` / `character.name` / `character.folder` | derived from the supplied `chrNNN` files and the shared character table |
| `originals[]` | relative path, size and SHA-256 of each copied original file |
| `palette` | palette mode (`stock` / `custom`), attached palette metadata |
| `source` | original paths/sizes/hashes of input files (informational) |

Loading a project re-hashes `original/` files and fails if an original is missing or altered. `original/` is
immutable from the tool's point of view: recovery means replacing the project.

## `extracted/catalog.json`

Contains:

- `character` (`id`, `name`, `folder`), source statistics for `.cg`, `.pat`, `.ha6`, `.pal`
- `sprites[]`: `id`, `name`, `file` (`sprites/NNNN.png`), `width`, `height`, `editable`, `unused`, `issue`,
  `referenceCount`, `tags`
- `sequences[]`: `id`, `name` (ASCII preview), `frameCount`, `totalDuration`, `cgLayerCount`, `patLayerCount`,
  `spriteIds`

## `extracted/sprites/NNNN.png`

- 8-bit indexed PNG (color type 3), same width/height as the `.cg` image bounds.
- Palette index 0 is transparent; indices 1..255 come from the active project palette. The PNG palette is
  written using `workingPngPalette(project)`: opacity forced for index > 0, index 0 fully transparent.
- Pixel values are palette indices. Import preserves indices and never quantizes.

Older projects can be regenerated with `uni2-sprite extract --project DIR --force`.

## `extracted/metadata/NNNN.json`

Per-sprite metadata: dimensions, bounds rectangle, `typeId`, `bpp`, `supported`, `unused`, `writableSpans`
(alignment rectangles used for editing), `animations` (sequence references) and `uses` (frames/layers/offsets).
Use this file, or MCP `format_inspect_cg_image`, to plan art inside writable spans.

## `edits/edits.json` and `edits/sprites/`

- `edits/edits.json` lists every edited sprite (id, dimensions, PNG path, SHA-256, changed pixel count, model
  timestamp) and records the original `.cg` hash it was validated against.
- `edits/sprites/NNNN.png` are 8-bit indexed PNGs that passed import validation (`CgFile::writeImage` on the
  original bytes, inside the spans, same dimensions).
- Reverting a sprite removes its PNG and index entry.
- `reconstructProjectCg` walks `edits/sprites`, validates every edit again and rewrites only changed pixel
  bytes into a copy of `original/chrNNN.cg`.

## `palette/palette.pal`

Present only when a custom palette is attached (`uni2-sprite palette set`, MCP `palette_write_custom` +
`palette_set_project`). Stored as a single UNI2-IM palette container (`pal::serializeFile`: 16-byte counted header
+ 1024-byte RGBA row + 136-byte `UNI2IMPL` trailer with name/creator/description). Removing it (`palette reset`,
`palette_clear_project`) restores stock row 0 / embedded palette previews. When building a package, this palette
can be embedded as `palette.pal` (or supply a different one with `--palette`).

## Variation package (`manifest.json`)

Built by `uni2-sprite build` / MCP `variation_build` / the editor, validated by `package validate`:

```
<outputRoot>/<CharacterFolder>/<VariantName>/
  manifest.json
  sprites/chrNNN.cg
  palette.pal            (optional)
```

Current packages use **manifest format 2** (`kind: "uni2-sprite-variant"`): only `manifest.json`,
`sprites/chrNNN.cg` and the optional `palette.pal` are written. Legacy format 1 packages (which also carry edited
`sprites/NNNN.png` files) remain readable by validation; `tools/assemble_mod.py` compiles format 1 or 2 input to
manifest format 2.

| Field | Content |
|---|---|
| `format`, `kind`, `generator` | `2`, `uni2-sprite-variant`, `Uni2-ModSprites-Addon 0.1.0` |
| `id`, `name`, `version`, `author`, `description` | variation identity; `id` is a slug `[a-z0-9][a-z0-9._-]{0,63}`; `name` is also the folder name and must be a safe Windows folder name |
| `character` | `{id, name, folder}` |
| `assets[]` | `{target, path, size, sha256}`; the target must be `data/chrNNN/chrNNN.cg` (`.pat` targets are rejected) and the path is `sprites/chrNNN.cg` |
| `sprites[]` | metadata-only entries `{id, width, height}` for each edited sprite; `path`, `size` and `sha256` (or any other field) are rejected in format 2. Legacy format 1 uses `{id, path, size, sha256, width, height}` and its PNGs must hash-match and round-trip to the `.cg` pixels |
| `palette` | `null` or `{path: "palette.pal", size, sha256, name}` |
| `safety` | `{gameplayDataModified:false, ha6Modified:false, scriptFilesModified:false, allowedTargetsOnly:true}` |
| `source` | `{tool, originalCgSha256, rebuiltCgSha256, editedSprites}` |

Validation rejects path traversal, absolute paths, unknown/unexpected files (including any `.png` in format 2),
mismatched sizes/hashes, unsafe targets (anything outside `data/<chr>/<chr>.cg`), `.ha6`/scripts/gameplay data and
corrupt archives; format 2 also checks each sprite's `id`/`width`/`height` against the parsed `.cg` image slots.
See [SPRITE_RECONSTRUCTION.md](SPRITE_RECONSTRUCTION.md) and [MOD_BUILDING.md](MOD_BUILDING.md).

## Editable sprite bundles (export/import)

A project can also be exported as an editable **bundle** (`uni2-sprite bundle export` / MCP `bundle_export`)
without rebuilding `.cg` files. A bundle is a directory or archive (`zip`, `tar`, `tar.gz`/`tgz`) with
`manifest.json`, `sprites/NNNN.png` (8-bit indexed PNGs), and an optional `palette/palette.pal` carrying the
project's custom palette. `bundle import` validates the manifest and character id, runs the palette pre-pass
(declared `palette/palette.pal` authoritative, otherwise consistent used-index PLTE differences captured when the
project palette is stock), applies changed PNGs to `edits/` transactionally (reverting sprites that match the
original, leaving untouched sprites alone), applies the target palette at the end (`paletteApplied` /
`palette_applied`; normalized edited PNGs carry it) and rejects mismatched dimensions/spans or palette
mismatches (`palette_mismatch` / `palette_inconsistent`) before writing. See
[BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md) for the manifest schema, archive limits and overwrite rules.
