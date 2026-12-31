# Referencia de Herramientas MCP

Generado desde `mcp/schemas/` (servidor `uni2-mcp`, 51 herramientas en 11 dominios). Regenere con `uni2-mcp --dump-schemas mcp/schemas` y `tools/generate_docs.py`.

Cada herramienta valida sus argumentos contra el esquema de entrada y su resultado contra el esquema de salida. Los binarios por dominio (`uni2-mcp-<domain>`) exponen las mismas herramientas que `uni2-mcp --domain <domain>`. Las descripciones de herramientas y los nombres de campos JSON permanecen en inglés (contrato de la API).

## Resumen

| Dominio | Binario del servidor | Herramientas |
|---|---|---|
| animations | `uni2-mcp-animations` | `animation_check`, `animation_info`, `animation_list`, `animation_sprites` |
| bundles | `uni2-mcp-bundles` | `bundle_export`, `bundle_import`, `bundle_inspect`, `bundle_validate`, `diagnostics_export`, `game_import_character`, `game_list_characters` |
| characters | `uni2-mcp-characters` | `character_audit_report`, `character_discover`, `character_inspect`, `character_list` |
| formats | `uni2-mcp-formats` | `format_inspect_cg`, `format_inspect_cg_image`, `format_inspect_ha6`, `format_inspect_palette`, `format_inspect_pat` |
| knowledge | `uni2-mcp-knowledge` | `knowledge_get_character`, `knowledge_get_format`, `knowledge_get_limitations`, `knowledge_search` |
| palettes | `uni2-mcp-palettes` | `palette_clear_project`, `palette_project_info`, `palette_set_project`, `palette_write_custom` |
| projects | `uni2-mcp-projects` | `audit_tail`, `project_create`, `project_extract`, `project_info`, `project_integrity` |
| reconstruction | `uni2-mcp-reconstruction` | `reconstruct_build`, `reconstruct_validate`, `reconstruct_verify` |
| scripts | `uni2-mcp-scripts` | `script_lua_capabilities`, `script_lua_run` |
| sprites | `uni2-mcp-sprites` | `sprite_compare`, `sprite_edit_pixels`, `sprite_export_png`, `sprite_import_png`, `sprite_info`, `sprite_list`, `sprite_render`, `sprite_revert` |
| variations | `uni2-mcp-variations` | `variation_build`, `variation_install`, `variation_list`, `variation_restore_backup`, `variation_validate` |

## animations

### `animation_check` — Check animation consistency heuristics

- Tipo: **solo lectura**

Check the project's animation/sprite consistency after edits: invalid .cg references, which animations are affected by each edited sprite, fully transparent edited sprites, opaque pixels touching the bitmap border (alignment/clipping heuristic) and sequences without visual layers. Heuristic checks complement, but do not replace, in-game visual review. Read-only.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `max_issues` | `integer` | no | Maximum issues returned (default 50) |
| `project_dir` | `string` | yes |  |

### `animation_info` — Inspect one animation sequence

- Tipo: **solo lectura**

Read one .ha6 sequence from the project's original animation file and return its frames (duration, hitbox/attackbox counters) and visual layers (slot, kind, sprite, offsets, sprite validity and modified status), bounded by max_frames. Read-only.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `max_frames` | `integer` | no | Frames with layer details to include (default 50) |
| `project_dir` | `string` | yes |  |
| `sequence_id` | `integer` | yes |  |

### `animation_list` — List animations/sequences

- Tipo: **solo lectura**

List .ha6 animation sequences mapped by the catalog with frame/layer/duration counts and unique .cg sprite counts. Supports case-insensitive substring filtering and pagination. Read-only.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `filter` | `string` | no | Case-insensitive substring over sequence id, code and name |
| `limit` | `integer` | no | Page size (default 100) |
| `offset` | `integer` | no | Skip this many matches (default 0) |
| `project_dir` | `string` | yes |  |

### `animation_sprites` — Map sequence and sprite usage

- Tipo: **solo lectura**

Mapping query: with sequence_id, list every .cg sprite used by that sequence; with sprite_id, list every animation that uses the sprite plus bounded frame/layer/offset usages. Read-only.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `max_usages` | `integer` | no | Maximum usage entries when querying a sprite (default 50) |
| `project_dir` | `string` | yes |  |
| `sequence_id` | `integer` | no | Sequence to list sprites for (mutually exclusive with sprite_id) |
| `sprite_id` | `integer` | no | Sprite to list animations/usages for (mutually exclusive with sequence_id) |

## bundles

### `bundle_export` — Export editable sprite bundle

- Tipo: **escritura**, no idempotente
- Escribe: Writes a directory, .zip, .tar, .tar.gz or .tgz sprite bundle to output_path (never game data/chrNNN); existing output needs overwrite+confirm_overwrite

Export editable sprites of a project as a portable bundle (directory, zip, tar, tar.gz/tgz) with raw indexed PNGs, manifest.json and optional custom palette. Sprites can be edited in any external image editor and re-imported with bundle_import. Never writes inside game data/chrNNN paths. Existing files or non-empty directories require overwrite=true and confirm_overwrite=true; directory bundles only replace empty folders or previous sprite bundles.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `confirm_overwrite` | `boolean` | no | Must also be true with overwrite to replace existing output |
| `format` | `string` | no | Bundle format; inferred from output_path when omitted |
| `include_palette` | `boolean` | no | Include the project custom palette when present (default true) |
| `only_modified` | `boolean` | no | Export only sprites with saved edits (default false) |
| `output_path` | `string` | yes | Destination file (.zip/.tar/.tar.gz/.tgz) or directory outside game data paths |
| `overwrite` | `boolean` | no | Allow replacing an existing bundle/output (default false) |
| `project_dir` | `string` | yes |  |
| `sprite_ids` | `array<integer>` | no | Optional subset of editable sprite ids (default: all editable sprites) |

### `bundle_import` — Import sprite bundle into project

- Tipo: **escritura**, no idempotente, destructiva
- Escribe: Writes <project_dir>/edits/sprites/NNNN.png, edits/index.json and palette/palette.pal after validating every bundle entry; never writes original/ or game files

Validate and import a sprite bundle (directory, zip, tar, tar.gz/tgz) into a project's edits. Every entry is checked before any write (manifest, safe paths, PNG/index dimensions and editability); indexed PNG palettes must be consistent across sprites or match a declared palette/palette.pal; a declared or captured indexed palette switches the project to that custom palette before edits are normalized. Modified or RGBA PNGs (accept_rgba=true) are re-encoded as indexed PNGs. Existing edits that would change require allow_overwrite=true and confirm_overwrite=true. dry_run=true validates and reports the plan without writing. Bundle must match the project's character id.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `accept_rgba` | `boolean` | no | Allow RGBA PNGs whose colors map losslessly back to palette indices (default false) |
| `allow_overwrite` | `boolean` | no | Allow replacing existing project edits when the bundle differs (default false) |
| `bundle_path` | `string` | yes |  |
| `confirm_overwrite` | `boolean` | no | Must also be true with allow_overwrite to replace existing edits |
| `dry_run` | `boolean` | no | Validate and classify without writing edits (default false) |
| `format` | `string` | no | Bundle format; inferred from bundle_path when omitted |
| `project_dir` | `string` | yes |  |

### `bundle_inspect` — Inspect a sprite bundle

- Tipo: **solo lectura**

Read and validate a sprite bundle (directory, zip, tar, tar.gz/tgz) without touching a project: parse manifest.json, verify paths and PNGs, report the manifest sprite table, file hashes, palette presence, whether PNGs were modified since export and non-fatal warnings. Read-only.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `bundle_path` | `string` | yes |  |
| `format` | `string` | no | Bundle format; inferred from bundle_path when omitted |

### `bundle_validate` — Validate a sprite bundle against a project

- Tipo: **solo lectura**

Read-only validation of a sprite bundle (directory, zip, tar, tar.gz/tgz) against a project and its .cg before importing. Reports every issue instead of stopping at the first: archive/container safety, manifest schema and character id, palette declaration/files, unexpected or missing entries, per-sprite id range/editability/dimensions, manifest size/hash mismatches (warnings), PNG header/decode and 8-bit palette-indexed requirement, detailed RGBA diagnostics (semi-transparent pixels, colours missing from the active palette or matching multiple indices with samples), non-zero pixels outside the stored alignment spans with coordinates, an exact writeImage probe on a copy of the .cg and changed_pixels versus the original. Returns structured valid=false with all issues when the bundle is invalid; never writes project edits or bundle files.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `accept_rgba` | `boolean` | no | Treat RGBA PNGs as acceptable when they map exactly and unambiguously to active palette indices (default false) |
| `bundle_path` | `string` | yes |  |
| `format` | `string` | no | Bundle format; inferred from bundle_path when omitted |
| `project_dir` | `string` | yes |  |

### `diagnostics_export` — Export AI-oriented palette-index diagnostics

- Tipo: **escritura**, no idempotente
- Escribe: Writes diagnostic artifacts (valid .pal, used-index chart, sprite overview, per-index 1-bit masks, CSV, layout.json, manifest.json, README.txt and optional zip) to output_dir; never modifies project, package or game files

Export generic palette-index diagnostics for any character from a project or a validated Type B variation package: a valid UNI2-IM counted .pal with distinct artificial colours per used index (unused dark, index 0 black), a 16x16 used-index chart PNG, a 2048px sprite overview PNG, per-index 1-bit mask sheets (4096px wide, shared crop layout), an index counts CSV with original palette row 0 colours, layout.json, manifest.json (file hashes, totals, used indices) and a localized README (language en, pt-BR or es). Palette mode original uses the stock/original row 0, active uses the project custom palette when set (or package palette.pal when present), embedded uses the .cg embedded palette, custom requires palette_file. Outputs are written outside the source folder; an existing non-empty output_dir or zip requires overwrite=true and confirm_overwrite=true.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `confirm_overwrite` | `boolean` | no | Must also be true with overwrite to replace existing output/zip |
| `create_zip` | `boolean` | no | Also archive the output folder as a zip (default false) |
| `label` | `string` | no | Artifact filename prefix (default: sanitized character name) |
| `language` | `string` | no | Language for README.txt (default en) |
| `output_dir` | `string` | yes | Destination folder for diagnostic artifacts, created outside the project/package |
| `overwrite` | `boolean` | no | Allow replacing existing diagnostic output/zip (default false) |
| `package_dir` | `string` | no | Validated Type B variation package directory (provide exactly one of project_dir or package_dir) |
| `palette_file` | `string` | no | Custom .pal file; only valid when palette_mode is custom |
| `palette_mode` | `string` | no | Palette row 0 used for original colour columns (default original) |
| `project_dir` | `string` | no | Editable project directory (provide exactly one of project_dir or package_dir) |
| `source` | `string` | no | Project sprite source: working edits or original .cg (default working) |
| `zip_path` | `string` | no | Optional zip output path; requires create_zip=true and defaults to <output_dir>.zip |

### `game_import_character` — Import character from game installation

- Tipo: **escritura**, no idempotente
- Escribe: Creates a new project directory with project.json, original/ copies and extracted/ sprites; reads game files without modifying them

Create a sprite editing project directly from a character found in the game installation (see game_list_characters). Copies the original .cg and optional .pal/.pat/.ha6 into the project's immutable original/ folder and optionally extracts all editable sprites. Use source to choose a specific candidate (source label, relative directory or absolute folder). The project_dir must be new or empty and must not be inside the game folder, data/chrNNN or UNI2-IM. Game files are never modified.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `character_id` | `string` | yes | Character id such as chr007 |
| `extract` | `boolean` | no | Extract all supported sprites immediately (default true) |
| `game_root` | `string` | yes | Game installation folder (or UNI2-IM/data folder) to read from |
| `name` | `string` | no | Optional project display name |
| `palette_path` | `string` | no | Optional custom UNI2-IM .pal to apply as the project palette |
| `project_dir` | `string` | yes | New or empty project directory outside the game folder |
| `source` | `string` | no | Optional candidate selection: source label (e.g. data or pack:sample), relative folder or absolute directory |

### `game_list_characters` — List characters in a game installation

- Tipo: **solo lectura**

Scan a UNI2 game installation or data folder for character files without modifying anything: checks <game_root>/chrNNN, <game_root>/data/chrNNN and <game_root>/UNI2-IM/Packs/*/data/chrNNN (also accepts UNI2-IM or Packs/data folders directly). Reports every candidate folder containing chrNNN.cg with sizes and optional SHA-256. Read-only.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `game_root` | `string` | yes | Game installation folder (or UNI2-IM/data folder) to scan read-only |
| `include_hashes` | `boolean` | no | Compute SHA-256 of each candidate .cg (default false; slow) |

## characters

### `character_audit_report` — Summarize compatibility audit report

- Tipo: **solo lectura**

Read a JSON report produced by uni2-sprite-audit and return the per-character compatibility matrix rows, optional status filter, and status counts. Read-only.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `report_path` | `string` | yes | Path to the report.json written by uni2-sprite-audit |
| `status` | `string` | no | Optional exact status filter (e.g. 'suportado', 'parcialmente suportado', 'em investigacao') |

### `character_discover` — Discover character files on disk

- Tipo: **solo lectura**

Scan an assets folder for chrNNN directories (directly or under data/) and report which original .cg/.pal/.pat/.ha6 files exist with sizes and optional SHA-256 hashes. Read-only; never modifies files.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `assets_root` | `string` | yes | Folder containing chrNNN/ directories, or a data/ folder containing chrNNN/ |
| `include_hashes` | `boolean` | no | Compute SHA-256 for each present file (default false; slow on large archives) |

### `character_inspect` — Inspect one character's original files

- Tipo: **solo lectura**

Locate one character's original files (by assets_root + character_id or explicit character_dir) and build the full read-only catalog: .cg image/editability/safety stats, sprite-to-animation usage from .ha6, .pat metadata counts and stock palette rows. Fails with a clear message when a file cannot be parsed. Does not imply in-game validation.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `assets_root` | `string` | no | Assets root containing chrNNN/ or data/chrNNN/; required unless character_dir is given |
| `character_dir` | `string` | no | Direct path to the folder containing chrNNN.cg/.pal/.pat/.ha6 (overrides assets_root lookup) |
| `character_id` | `string` | yes | Character id such as chr007 |
| `include_hashes` | `boolean` | no | Include SHA-256 of original files (default false) |
| `max_sequences` | `integer` | no | Sequences to include (default 10) |

### `character_list` — List catalogued playable characters

- Tipo: **solo lectura**

Return the static catalog of playable character ids (chr000..chr027), names and folder names known to the core. Read-only; does not scan disk and does not imply compatibility.

_Sin entradas._

## formats

### `format_inspect_cg` — Inspect .cg archive

- Tipo: **solo lectura**

Parse a BMP Cutter3 (.cg) archive read-only and report image counts, pixel bytes, page count, in-place safety flags and (optionally) a bounded list of image headers.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `include_images` | `boolean` | no | Include up to max_images image headers (default false) |
| `max_images` | `integer` | no | Maximum image headers to include (default 25) |
| `path` | `string` | yes |  |

### `format_inspect_cg_image` — Inspect one .cg image

- Tipo: **solo lectura**

Read one image header from a .cg archive, list its alignment rectangles and byte spans, and decode its indexed pixels read-only (with an index histogram).

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `image_id` | `integer` | yes |  |
| `include_histogram` | `boolean` | no | Include nonzero index histogram entries (default true) |
| `path` | `string` | yes |  |

### `format_inspect_ha6` — Inspect .ha6 animation data

- Tipo: **solo lectura**

Parse Hantei6DataFile (.ha6) read-only and report sequences, frames and layer counts. Optionally include layer details for the first sequences. Gameplay tables are skipped and .ha6 is never written.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `include_layers` | `boolean` | no | Include frame/layer details for included sequences (default false) |
| `max_sequences` | `integer` | no | Sequences to include (default 8) |
| `path` | `string` | yes |  |

### `format_inspect_palette` — Inspect .pal file

- Tipo: **solo lectura**

Identify a stock character .pal (multiple rows after a 16-byte header) or a UNI2-IM custom .pal (raw row, UIPL/UI2E container) and return metadata plus a bounded sample of row colours.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `max_colors` | `integer` | no | How many colour entries of row 0 to sample (default 16) |
| `path` | `string` | yes |  |

### `format_inspect_pat` — Inspect .pat archive

- Tipo: **solo lectura**

Parse PAniDataFile (.pat) metadata read-only: counts of patterns, parts, atlases and bounded atlas headers. Texture payloads are not decoded and .pat is never written.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `max_items` | `integer` | no | Atlas entries to include (default 10) |
| `path` | `string` | yes |  |

## knowledge

### `knowledge_get_character` — Read character knowledge facts

- Tipo: **solo lectura**

Return knowledge-base facts tagged with a character id (structural findings, limitations, validation evidence). Read-only.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `character_id` | `string` | yes | Character id such as chr007 |
| `knowledge_root` | `string` | no |  |

### `knowledge_get_format` — Read format facts

- Tipo: **solo lectura**

Return the full knowledge facts documented for a game file format (tags/id matching e.g. cg, pal, pat, ha6). Read-only.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `format` | `string` | yes | Format name: cg, pal, pat or ha6 |
| `knowledge_root` | `string` | no |  |

### `knowledge_get_limitations` — Read known limitations

- Tipo: **solo lectura**

Return known technical limitations from the knowledge base, optionally filtered to a character (facts tagged with that character_id). Read-only.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `character_id` | `string` | no | Optional character filter such as chr007 |
| `knowledge_root` | `string` | no |  |
| `limit` | `integer` | no | Maximum facts (default 50) |

### `knowledge_search` — Search technical knowledge base

- Tipo: **solo lectura**

Full-text search (all whitespace-separated terms must match, case-insensitive) over the shared knowledge/index.json facts about formats, characters and limitations. Optional category and character_id filters. Read-only.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `category` | `string` | no | Optional exact category filter (format, limitation, character, workflow, ...) |
| `character_id` | `string` | no | Optional character filter such as chr007 |
| `knowledge_root` | `string` | no | Folder containing index.json (default: env UNI2_SPRITE_KNOWLEDGE_ROOT, ./knowledge, or nearest ancestor knowledge/) |
| `limit` | `integer` | no | Maximum results (default 10) |
| `query` | `string` | yes |  |

## palettes

### `palette_clear_project` — Revert project to stock palette

- Tipo: **escritura**
- Escribe: Removes <project_dir>/palette/palette.pal when present and updates project.json; never modifies original/

Remove the project's custom palette and fall back to the stock .pal row 0 (or the embedded .cg palette if no stock row exists). Saved sprite edits are unaffected.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `project_dir` | `string` | yes |  |

### `palette_project_info` — Inspect project palette

- Tipo: **solo lectura**

Describe the active palette of a project: custom .pal vs stock/embedded mode, metadata, stock row count, unique colour count and a bounded sample of colour entries. Read-only.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `max_colors` | `integer` | no | Number of colour entries to return (default 32) |
| `project_dir` | `string` | yes |  |

### `palette_set_project` — Apply custom palette to project

- Tipo: **escritura**
- Escribe: Writes <project_dir>/palette/palette.pal and updates project.json; never modifies original/

Apply a UNI2-IM custom .pal file as the project's active palette (saved in palette/palette.pal and referenced by project.json). Sprites are stored as palette indices, so saved edits are preserved; previews and future variation packages use the new palette. Read-only on the source .pal.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `pal_path` | `string` | yes | Custom .pal file to apply |
| `project_dir` | `string` | yes |  |

### `palette_write_custom` — Create UNI2-IM custom .pal

- Tipo: **escritura**, no idempotente
- Escribe: Writes one UNI2-IM custom .pal file to output_path (never game data/chrNNN); existing files need overwrite+confirm_overwrite

Create a UNI2-IM custom palette file from a stock .pal (row 0) or existing custom .pal plus RGB overrides for indices 1..255 (index 0 stays transparent). Writes only to an explicit non-game output path; existing files require overwrite=true and confirm_overwrite=true.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `base_pal_path` | `string` | yes | Stock .pal (uses row 0) or existing custom .pal |
| `colors` | `array<object>` | yes |  |
| `confirm_overwrite` | `boolean` | no |  |
| `creator` | `string` | no |  |
| `description` | `string` | no |  |
| `name` | `string` | no |  |
| `output_path` | `string` | yes | Destination .pal file outside game data paths |
| `overwrite` | `boolean` | no |  |

## projects

### `audit_tail` — Read MCP audit log

- Tipo: **solo lectura**

Return the most recent entries of the local MCP write audit log (JSON Lines). Every non-read-only tool call is recorded with timestamp, server, arguments and result summary.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `limit` | `integer` | no | Number of newest entries to return (default 50) |

### `project_create` — Create sprite project

- Tipo: **escritura**, no idempotente
- Escribe: Creates project.json, copies originals (including optional csel/ava templates) into <project_dir>/original/, and optionally extracts PNGs/metadata into <project_dir>/extracted/

Create a UNI2 sprite editing project from original .cg/.pal/.pat/.ha6 files and optional original csel/ava .cg templates (data/_csel/csel_chrNNN.cg and grpdat/Network/new/avater/ava_chrNNN.cg). The project folder must be empty or absent. Originals are copied and hashed; extraction is performed immediately by default. Read-only with respect to the supplied source files.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `ava_path` | `string` | no | Optional original grpdat/Network/new/avater/ava_chrNNN.cg template; inferred when the game folder layout is present |
| `cg_path` | `string` | yes | Path to the character's original .cg file |
| `csel_path` | `string` | no | Optional original data/_csel/csel_chrNNN.cg template; inferred when the game folder layout is present |
| `extract` | `boolean` | no | Extract all supported sprites immediately (default true) |
| `ha6_path` | `string` | no | Optional .ha6 path; inferred from the .cg sibling when omitted |
| `name` | `string` | yes | Display name of the project |
| `pal_path` | `string` | no | Optional stock .pal path; inferred from the .cg sibling when omitted |
| `palette_path` | `string` | no | Optional custom UNI2-IM .pal to use as the project palette |
| `pat_path` | `string` | no | Optional .pat path; inferred from the .cg sibling when omitted |
| `project_dir` | `string` | yes | New or empty directory that will hold project.json and all project data |

### `project_extract` — Extract project sprites

- Tipo: **escritura**
- Escribe: Writes indexed PNGs and metadata JSON files under <project_dir>/extracted/ (never touches original/)

Extract (or force re-extract) every supported .cg image as an 8-bit indexed PNG plus metadata under the project's extracted/ folder. Existing extracted files are kept unless force is true.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `force` | `boolean` | no | Overwrite already extracted PNG/metadata files (default false) |
| `project_dir` | `string` | yes |  |

### `project_info` — Inspect sprite project

- Tipo: **solo lectura**

Load an existing project, verify its original files against project.json hashes, and report catalog, palette, extraction and edit status without changing any file.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `project_dir` | `string` | yes | Project directory containing project.json |

### `project_integrity` — Verify project originals

- Tipo: **solo lectura**

Check that the project's original/ files still match the sizes and SHA-256 hashes recorded in project.json. Returns an error result if any original was modified or is missing.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `project_dir` | `string` | yes |  |

## reconstruction

### `reconstruct_build` — Rebuild and write .cg archive

- Tipo: **escritura**, no idempotente, destructiva
- Escribe: Writes one rebuilt .cg file to output_cg_path (never game data/chrNNN, never .ha6/.pat, never project original/); existing files need overwrite+confirm_overwrite

Reconstruct the real .cg archive from the original and saved indexed sprite edits, validate and round-trip verify it, then write it to an explicit output_cg_path. Refuses game data/chrNNN paths, project original/ and .ha6/.pat targets; overwrites only with overwrite=true and confirm_overwrite=true.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `confirm_overwrite` | `boolean` | no | Second explicit confirmation for overwrite |
| `output_cg_path` | `string` | yes | Destination .cg file outside game data paths |
| `overwrite` | `boolean` | no | Allow replacing an existing output file (default false) |
| `project_dir` | `string` | yes |  |
| `verify` | `boolean` | no | Validate and round-trip before writing (default true) |

### `reconstruct_validate` — Validate project for reconstruction

- Tipo: **solo lectura**

Validate that a project's originals match project.json hashes, its saved sprite edits are dimensionally consistent, and its .cg archive is in-place safe. Read-only: performs no reconstruction and writes nothing.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `project_dir` | `string` | yes | Project directory containing project.json |

### `reconstruct_verify` — Verify reconstruction in memory

- Tipo: **solo lectura**

Rebuild the .cg archive in memory from the immutable original plus saved sprite edits and verify it end-to-end (independent validation, round-trip, project round-trip, byte identity outside edited pixel spans). Reports hashes, changed bytes and bounded changed ranges without writing.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `max_ranges` | `integer` | no | Changed byte ranges to include (default 20) |
| `project_dir` | `string` | yes |  |

## scripts

### `script_lua_capabilities` — Describe Lua sandbox API

- Tipo: **solo lectura**

Return the exact Lua sandbox globals, available and blocked libraries, configurable limits and a working example script. Read-only; intended for agents before calling script_lua_run.

_Sin entradas._

### `script_lua_run` — Run sandboxed Lua inspection script

- Tipo: **solo lectura**

Run a bounded, sandboxed Lua 5.4 script against a loaded project. Scripts get read-only helpers (log, fail, app.project/sprites/edited/palette/sprite_stats) and no os/io/package/debug or filesystem access. Provide exactly one of script_text or script_path. Returns logs, failures, exit_code, memory peak and instruction count; never modifies the project.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `instruction_budget` | `integer` | no | Approximate VM instruction budget (default 20000000) |
| `memory_mb` | `integer` | no | Lua memory limit in MiB (default 16) |
| `project_dir` | `string` | yes | Project directory containing project.json |
| `script_path` | `string` | no | Path to a .lua file (mutually exclusive with script_text) |
| `script_text` | `string` | no | Inline Lua source (mutually exclusive with script_path) |

## sprites

### `sprite_compare` — Compare original and edited sprite

- Tipo: **solo lectura**

Compare the immutable original bitmap of a sprite with its current working bitmap (saved edit or original). Reports changed pixel count, bounding box and optional changed samples.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `max_samples` | `integer` | no | Maximum changed pixel samples (default 20) |
| `project_dir` | `string` | yes |  |
| `sprite_id` | `integer` | yes |  |

### `sprite_edit_pixels` — Paint sprite palette indices

- Tipo: **escritura**, no idempotente
- Escribe: Writes edits/sprites/NNNN.png and updates edits/edits.json inside the project (original .cg and original/ untouched)

Edit the real sprite bitmap by setting palette indices at pixel coordinates. Applies changes on top of the current working image, preserves dimensions, rejects out-of-bounds coordinates/indices, and saves a validated indexed PNG edit in the project. Index 0 is transparent; never quantises colours.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `changes` | `array<object>` | yes | Pixel changes in paint order; later entries override earlier ones at the same coordinate |
| `project_dir` | `string` | yes |  |
| `sprite_id` | `integer` | yes |  |

### `sprite_export_png` — Export sprite preview PNG

- Tipo: **escritura**, no idempotente
- Escribe: Writes one rendered PNG to the explicit output_path (never overwrites without allow_overwrite+confirm_overwrite; never game data paths)

Export a sprite PNG to an explicit output path: by default a rendered RGBA preview (original, working/edited, or comparison); with indexed=true the raw 8-bit palette-indexed PNG suitable for external editing and sprite_import_png (scale 1, no background/compare). Existing files require both allow_overwrite=true and confirm_overwrite=true.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `allow_overwrite` | `boolean` | no | Permit replacing an existing output file (default false) |
| `background` | `string` | no |  |
| `compare` | `boolean` | no |  |
| `confirm_overwrite` | `boolean` | no | Second explicit confirmation required together with allow_overwrite |
| `indexed` | `boolean` | no | Write the raw 8-bit palette-indexed PNG (for external editing / re-import) instead of a rendered preview (default false) |
| `output_path` | `string` | yes |  |
| `project_dir` | `string` | yes |  |
| `scale` | `integer` | no |  |
| `sprite_id` | `integer` | yes |  |
| `which` | `string` | no |  |

### `sprite_import_png` — Import sprite PNG edit

- Tipo: **escritura**, no idempotente
- Escribe: Writes edits/sprites/NNNN.png and updates edits/edits.json inside the project (original .cg and original/ untouched)

Import an edited PNG over one sprite. An 8-bit palette-indexed PNG is required by default, preserving exact palette indices; set accept_rgba=true only for RGBA PNGs whose opaque colours map unambiguously onto the active palette. Dimensions must match; importing the original removes the edit.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `accept_rgba` | `boolean` | no | Also accept RGBA PNGs with exact unambiguous palette mapping (default false) |
| `png_path` | `string` | yes |  |
| `project_dir` | `string` | yes |  |
| `sprite_id` | `integer` | yes |  |

### `sprite_info` — Inspect one project sprite

- Tipo: **solo lectura**

Return full metadata for one sprite: bounds, format, editability, modified status, files and its .ha6 animation/frame uses.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `include_usages` | `boolean` | no | Include bounded usage list and animation names (default true) |
| `project_dir` | `string` | yes |  |
| `sprite_id` | `integer` | yes |  |

### `sprite_list` — List project sprites

- Tipo: **solo lectura**

List catalogued .cg sprites of a project with dimensions, editability, reference counts, animation/frame usage and modified status. Supports substring filtering, offset and limit pagination.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `editable_only` | `boolean` | no | Only editable sprites (default false) |
| `filter` | `string` | no | Case-insensitive substring matched against sprite id and name |
| `limit` | `integer` | no | Page size (default 100) |
| `offset` | `integer` | no | Skip this many matching sprites (default 0) |
| `only_modified` | `boolean` | no | Only sprites with a saved edit (default false) |
| `project_dir` | `string` | yes |  |

### `sprite_render` — Render sprite preview PNG

- Tipo: **solo lectura**

Render a sprite (original, working, or side-by-side comparison) with palette preview, selected background and nearest-neighbour zoom. Returns PNG bytes as base64 plus dimensions and SHA-256.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `background` | `string` | no | Preview background (default checker) |
| `compare` | `boolean` | no | Render original and working side by side (default false) |
| `project_dir` | `string` | yes |  |
| `scale` | `integer` | no | Nearest-neighbour zoom factor (default 2) |
| `sprite_id` | `integer` | yes |  |
| `which` | `string` | no | Image to render when compare is false (default working) |

### `sprite_revert` — Revert sprite edits

- Tipo: **escritura**
- Escribe: Removes one or all files under edits/sprites/ and updates edits/edits.json (recovery to original)

Revert one sprite (sprite_id) or every edited sprite (all=true) to the original .cg bitmap by deleting its saved edit and updating edits/edits.json.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `all` | `boolean` | no | Revert every edited sprite (default false) |
| `project_dir` | `string` | yes |  |
| `sprite_id` | `integer` | no |  |

## variations

### `variation_build` — Build Type B variation package

- Tipo: **escritura**, no idempotente
- Escribe: Creates <output_root>/<CharacterFolder>/<Name>/{manifest.json,sprites/chrNNN.cg,sprites/csel_chrNNN.cg?,sprites/ava_chrNNN.cg?,palette.pal?} outside the game (manifest format 2)

Build and validate a compiled Type B sprite variation package from a project with saved edits: rebuilt full .cg archive, optional palette and manifest format 2 with sprite metadata, hashes and safety flags. When the project has optional original csel/ava templates, battle edits matched by image name also derive data/_csel/csel_chrNNN.cg and grpdat/Network/new/avater/ava_chrNNN.cg. Never target game data files directly; refuses existing package folders unless overwrite=true.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `author` | `string` | no |  |
| `description` | `string` | no |  |
| `id` | `string` | no | Optional slug (default derived from name) |
| `name` | `string` | yes | Display name and package folder name, e.g. 'Variant' |
| `output_root` | `string` | yes | Root folder that receives <CharacterFolder>/<Name>/ (not inside game data/chrNNN) |
| `overwrite` | `boolean` | no | Replace an existing package directory (default false) |
| `palette_override` | `string` | no | Optional UNI2-IM .pal path packaged instead of the project palette |
| `project_dir` | `string` | yes |  |
| `version` | `string` | no | Semantic-ish version string (default 1.0.0) |

### `variation_install` — Install variation into UNI2-IM

- Tipo: **escritura**, no idempotente, destructiva
- Escribe: Copies a validated package into <uni2_im_root>/Packs/ModSprites/<Character>/<Name>/; backs up any replaced variation first; never writes game data/chrNNN files

Install a validated multi-file variation package into a UNI2-IM installation's Packs/ModSprites folder. Requires explicit confirm=true. If a variation with the same folder already exists, overwrite=true is required and the existing folder is backed up first so variation_restore_backup can recover it. Never modifies original game files under data/chrNNN.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `confirm` | `boolean` | yes | Must be true: explicit authorization to install into UNI2-IM |
| `overwrite` | `boolean` | no | Replace an existing variation folder after backing it up (default false) |
| `package_dir` | `string` | yes |  |
| `uni2_im_root` | `string` | yes | UNI2-IM installation root (contains Packs/ModSprites/) |

### `variation_list` — List installed variations and backups

- Tipo: **solo lectura**

Enumerate installed variations under <uni2_im_root>/Packs/ModSprites/<Character>/<Variation>/manifest.json with validation status, and optionally recent overwrite backups stored in the MCP state directory. Read-only.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `include_backups` | `boolean` | no | Include backup packages created before overwrites (default true) |
| `max_backups` | `integer` | no | Maximum backup entries to list (default 20) |
| `uni2_im_root` | `string` | yes | UNI2-IM installation root (contains Packs/ModSprites/) |

### `variation_restore_backup` — Restore variation backup

- Tipo: **escritura**, no idempotente, destructiva
- Escribe: Copies a validated backup package back into <uni2_im_root>/Packs/ModSprites/<Character>/<Name>/; backs up any replaced variation first

Restore a previously backed-up variation package (for example backup_path returned by variation_install) back into UNI2-IM Packs/ModSprites. Requires explicit confirm=true; if the destination already exists, overwrite=true is required and the current variation is backed up first. Never modifies game data/chrNNN.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `backup_dir` | `string` | yes | Backup package directory to restore |
| `confirm` | `boolean` | yes | Must be true: explicit authorization to modify UNI2-IM Packs/ModSprites |
| `overwrite` | `boolean` | no | Replace an existing variation folder after backing it up (default false) |
| `uni2_im_root` | `string` | yes |  |

### `variation_validate` — Validate variation package

- Tipo: **solo lectura**

Strictly validate a Type B variation package directory: manifest schema (format 2 with up to three assets, battle data/chrNNN/chrNNN.cg plus optional data/_csel/csel_chrNNN.cg and grpdat/Network/new/avater/ava_chrNNN.cg; plus legacy format 1 PNG round-trip), allowed target paths, safe relative paths, sizes/hashes, archive parse, sprite metadata against .cg bounds, palette and absence of unexpected/PNG/gameplay files. Read-only.

| Entrada | Tipo | Obligatorio | Descripción |
|---|---|---|---|
| `package_dir` | `string` | yes |  |

