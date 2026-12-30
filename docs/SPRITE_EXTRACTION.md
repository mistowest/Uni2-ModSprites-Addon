# Sprite Extraction

## Inputs

Original character files inside a game data folder, e.g. `data/chr007/chr007.{cg,pal,pat,ha6}`. This repository does
not ship any game file. Character folders are discovered by `character_discover` (folders named `chrNNN` containing
`chrNNN.cg`), or supplied explicitly to the CLI/editor.

## Pipeline

1. `project create` copies the supplied `.cg` (required) and `.pal`, `.pat`, `.ha6` (optional) into
   `<project>/original/` and records sizes + SHA-256 in `project.json`. Extraction runs immediately unless
   `--no-extract`.
2. **CgFile::parse** validates the whole table before anything else: header, image table, alignment records, span
   offsets/lengths. Statistics: pages, alignment count, image count, unused/unsupported images, pixel bytes,
   overlapping/out-of-bounds spans, `inPlaceSafe`.
3. **PatFile::parse** (if present) and **Ha6File::parse** (if present) collect layer/sequence/frame information.
4. **Catalog** links sprites to `.ha6` sequences and `.pat` layers and writes `extracted/catalog.json`:
   - `character`, `source` (sizes/hashes), `cg`/`pat`/`ha6` statistics
   - `sprites`: id, name, file, dimensions, editable flag, unused flag, issue, reference count
   - `sequences`: id, name (ASCII preview), frameCount, totalDuration, cgLayerCount, patLayerCount, sprite ids
5. For every supported image:
   - `CgFile::readImage` produces the bounds-sized 8bpp bitmap (palette indices, 0 = transparent). Pixels outside spans
     inside the bounds remain 0.
   - The bitmap is encoded as an 8-bit indexed PNG (`extracted/sprites/NNNN.png`) with the active preview palette, no
     quantisation and no RGBA conversion. Index 0 is marked transparent.
   - `extracted/metadata/NNNN.json` stores dimensions, bounds, type, bpp, usage (`animations`, `uses`).
6. Unsupported images are never written as sprites; they remain listed in the catalog with `editable: false` and an
   `issue` description. Stock characters have none.

## Active palette used for previews

Preview rendering resolves the active palette in this order:

1. Custom palette attached to the project (`palette/palette.pal`, 1024 bytes), else
2. Row 0 of the stock `.pal` copied into the project, else
3. The `.cg` embedded palette (alpha forced opaque).

Index 0 is always transparent regardless of palette alpha.

## Determinism and integrity

- Extraction is deterministic for the same inputs.
- `extract --force` re-extracts; without `--force` existing files are kept and reported as `already_present`.
- Project integrity (`validate` / `project_integrity`) re-hashes `original/` against `project.json` and reports
  missing/changed files.

## Large character statistics (audit, installed build)

Every stock character has 1000 `.ha6` sequences and 130 `.pal` rows; `.cg` image counts range from 603 (Mika) to 1598
(Izumi), file sizes from ~31.5 MB (Linne) to ~143.2 MB (Waldstein). See
[CHARACTER_COMPATIBILITY.md](CHARACTER_COMPATIBILITY.md).

## Tools

- CLI: `uni2-sprite extract --project DIR [--id N] [--force] [--json]`, `uni2-sprite inspect cg FILE [--json]`.
- MCP: `project_extract`, `format_inspect_cg`, `format_inspect_cg_image`, `format_inspect_palette`,
  `format_inspect_pat`, `format_inspect_ha6`, `animation_list`, `animation_info`, `animation_sprites`,
  `sprite_list`, `sprite_info`.
