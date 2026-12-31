---
name: export-diagnostics
description: Export generic AI-oriented palette-index diagnostics for any character from a project or validated Type B variation package, and understand the add-on Diagnostics button output.
---

# Export palette-index diagnostics

## Objective

Produce a consistent, machine-readable diagnostic bundle for any of the 28 characters without
per-character code, so an agent or artist can see which palette indices each sprite really uses,
which pixels belong to each index, and how the original palette row 0 maps those indices. The
exporter is available from the CLI, MCP (`diagnostics_export`) and the add-on's **Sprite
Variations** window per valid variation.

## Prerequisites

- Either an existing project for the character (`project_create` / `game_import_character`) or a
  validated Type B variation package directory (`manifest.json` + `sprites/chrNNN.cg`).
- A destination folder outside the project/package and outside game `data/chrNNN` paths, and not
  inside `original/`. Existing non-empty output or zip targets require explicit overwrite consent.
- Optional custom `.pal` only when `palette_mode` is `custom`.

## Knowledge

- The implementation is one generic module (`src/diagnostics/src/Diagnostics.cpp`) driven by
  `DiagnosticsSource`; no character tables, branches or bundled game art exist in the repository.
  Fact `workflow-diagnostics-export`.
- Output files use the artifact prefix `label` (default: sanitized character name):
  - `<label>_Diagnostic.pal` — valid UNI2-IM counted `.pal` with artificial distinct colours for
    used indices, dark unused entries and black index 0;
  - `<label>_UsedIndices.png` — 16×16 used-index chart;
  - `<label>_DiagnosticSprites.png` — 2048px-wide sprite overview using the diagnostic palette;
  - `masks/index_NNN.png` — one 1-bit mask sheet per used index (001..254), 4096px wide, shared
    crop layout across all sprites; index 0 and unused indices have no mask;
  - `<label>_IndexCounts.csv` — per-sprite and total pixel counts per index plus original palette
    row 0 colours;
  - `layout.json` — exact sprite crop layout used by the masks (id, file, x, y, width, height,
    original crop);
  - `manifest.json` — relative file hashes/sizes, totals, used indices and export metadata;
  - `README.txt` — localized explanation in `en` (default), `pt-BR` or `es`.
- Palette modes (`palette_mode` / `--palette`):
  - `original` (default): stock `.pal`/original row 0 (fallback outside a project: package
    palette row 0 when present, otherwise embedded);
  - `active`: project custom palette when set, otherwise original; for a package, package
    `palette.pal` when present, otherwise the `.cg` embedded palette;
  - `embedded`: `.cg` embedded palette at offset `0x14` with alpha forced to 255;
  - `custom`: requires `palette_file` / `--palette-file`, read with the `.pal` parser.
- Source modes (`source` / `--source`): project sprites default to `working` (saved edits) and
  accept `original`; package sprites come from the validated rebuilt `.cg`.
- The add-on status window (`F1 -> Mod -> Sprite Variations — Status`) exposes a **Diagnostics** /
  **Diagnósticos** / **Diagnósticos** button on each valid variation, writing `<Character>/<id>` and the
  language to `diagnostics.request`. The add-on's background worker consumes the request
  (`takeDiagnosticsRequest`) and starts a separate low-priority Win32 diagnostics thread running
  `exportVariationDiagnostics` with `paletteMode: "original"` (no host callbacks from the worker);
  completion is published under a lock and drained by `OnFrame` on the game thread for the log line
  and toast, so the game frame loop is not blocked while the masks/images are encoded. The worker writes to
  `<UNI2-IM>/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`; only one export
  runs at a time (another request is consumed and ignored with a warning) and it never modifies
  package, project or game files. In-game button behavior, responsiveness during export and file
  pickup are **not verified** here (status *Under investigation*).

## MCP Tools

- `diagnostics_export` — export diagnostics from exactly one source (project or validated
  package); validates the destination, source, palette mode and overwrite guards
- `bundle_validate` — read-only validation of a validation bundle when preparing source sprites
- `variation_validate` — confirm a Type B package is valid before exporting from a package
- `project_integrity` — confirm the source project is intact before exporting
- `knowledge_get_character` — read the recorded character metadata and facts

## Procedure

1. Confirm the source: run `project_integrity` for a project, or `variation_validate` for a
   Type B package. Do not export from an invalid package.
2. Choose the destination outside the source and outside game data paths, e.g.
   `/tmp/diagnostics/<label>`. Decide `label`, `language` (`en`, `pt-BR` or `es`) and
   `palette_mode` (`original` by default). For `palette_mode="custom"`, pass `palette_file`.
3. Call `diagnostics_export` with `project_dir` **or** `package_dir` (never both), `output_dir`,
   and optionally `label`, `language`, `palette_mode`, `palette_file`, `source`, `create_zip`,
   `zip_path`, `overwrite` and `confirm_overwrite`. CLI equivalent:

   ```bash
   uni2-sprite diagnostics export --project DIR --out OUT [--source working|original] \
     [--palette original|active|embedded|custom] [--palette-file FILE.pal] \
     [--label NAME] [--lang en|pt-BR|es] [--zip] [--force] [--json]
   # or: --package DIR instead of --project DIR
   ```

4. Inspect the returned structured fields: `output_dir`, `source_kind`, `source_name`,
   `character_id`, `palette_mode`, `palette_file`, `palette_sha256`, `palette_rows`,
   `used_index_count`, `used_index_list`, `mask_count`, `mask_files`, `sprite_count`,
   `total_pixels`, `opaque_pixels`, `transparent_pixels`, `files`, `manifest_sha256` and the
   relative artifact paths (`diagnostic_palette`, `chart`, `overview`, `index_counts_csv`,
   `layout`, `readme`, `manifest`), plus `zip_path`/`zip_sha256` when requested.
5. Use the artifacts for analysis: read `manifest.json` / `layout.json` to locate exact sprites
   and crops, read the CSV for per-index usage and original colours, inspect the chart, overview
   and mask sheets to plan palette or pixel edits.
6. To re-export into the same folder or zip, pass both `overwrite=true` and
   `confirm_overwrite=true` (CLI `--force`) and obtain explicit user consent first.

## Examples

```json
{"name": "diagnostics_export", "arguments": {
  "project_dir": "/work/character",
  "output_dir": "/work/diagnostics/character",
  "language": "pt-BR",
  "palette_mode": "original",
  "create_zip": true
}}
```

```json
{"name": "diagnostics_export", "arguments": {
  "package_dir": "/work/packages/Character/Variant",
  "output_dir": "/work/diagnostics/variant",
  "label": "Variant",
  "palette_mode": "active"
}}
```

CLI package export:

```bash
uni2-sprite diagnostics export --package /work/packages/Character/Variant \
  --out /work/diagnostics/variant --lang en --json
```

## Cautions

- Never write diagnostics inside the project/package source folder, `original/` or game data
  paths; the CLI/MCP reject those locations.
- `overwrite=true` with `confirm_overwrite=true` replaces an existing non-empty output folder or
  zip; treat it as destructive and ask the user first.
- Palette mode affects only the palette used for masks/CSV/original-colour columns and the
  diagnostic palette description; it never modifies the project palette, package or `.cg`.
- Do not treat the artificial diagnostic palette as a game-ready colour scheme; it exists to
  separate indices visually.
- In the add-on, wait for the completion toast/log line before requesting another Diagnostics
  export; a request made while an export is already running is consumed and ignored with a warning.

## Limitations

- Diagnostics are static analysis of sprite pixels and palettes; they do not render animations or
  verify in-game behaviour.
- Masks cover indices 001..254 only; index 0 is transparency and unused indices have no mask.
- The add-on's Diagnostics button exports folder-only with `paletteMode=original` on a background
  worker thread; zip creation and other palette modes are available through CLI/MCP.
- In-game status of the add-on menu button, non-blocking background export and exported folder
  pickup is **not verified** in this environment (status *Under investigation*).

## Error Handling

- "provide exactly one of project_dir or package_dir" / CLI "requires exactly one of --project
  DIR or --package DIR": supply one source only.
- Output exists: the tool refuses unless both overwrite and confirm_overwrite (or `--force`) are
  set; choose a new folder or obtain consent.
- `palette_file` without `palette_mode=custom`: fix the mode or omit the file.
- Invalid `.pal` or invalid package: inspect the error message, fix or rebuild the source with
  `variation_validate`, and retry.
- Output inside game data/project original: choose a destination outside the source tree.
- Add-on log "diagnostics export already running": also wait for the running export's completion
  toast/log line before pressing **Diagnostics** again.

## Validation

- `diagnostics_export` returns `ok=true`, `writes_performed=true`, `sprite_count > 0`, a non-empty
  `files` list, `manifest.json` present in `files`, and `manifest_sha256` matching the manifest.
- `output_dir` contains the diagnostic `.pal`, chart, overview, CSV, `layout.json`,
  `manifest.json`, `README.txt` and `masks/index_NNN.png` for every used index; the source project
  or package hashes are unchanged.
- `language` in output matches `README.txt` language; `used_index_count == len(mask_files)` (where
  index 0 and unused entries are excluded).
- In-game add-on button status remains *Under investigation* until manually tested.

## References

- [DIAGNOSTICS_EXPORT.md](../../../docs/DIAGNOSTICS_EXPORT.md)
- [BUNDLE_TRANSFER.md](../../../docs/BUNDLE_TRANSFER.md)
- [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md)
- [MCP_TOOLS_REFERENCE.md](../../../docs/MCP_TOOLS_REFERENCE.md)
- [PALETTE_INTEGRATION.md](../../../docs/PALETTE_INTEGRATION.md)
- [validate-bundle Skill](../validate-bundle/SKILL.md)
