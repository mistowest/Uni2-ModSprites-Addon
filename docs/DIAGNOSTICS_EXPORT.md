# Diagnostics Export

`Uni2-ModSprites-Addon` includes one generic, AI-oriented diagnostics exporter for all 28 stock
characters. It reads indexed sprite data and an optional palette source, then writes a compact
machine-readable and visual report about which palette indices every sprite uses. There is no
per-character table or branch, no game asset is embedded in the repository, and diagnostics never
modify the project, package, game files or gameplay data.

## Entry points

- **CLI**:
  `uni2-sprite diagnostics export (--project DIR | --package DIR) --out DIR [--source working|original] [--palette original|active|embedded|custom] [--palette-file FILE.pal] [--label NAME] [--lang en|pt-BR|es] [--zip] [--force] [--json]`
- **MCP**: `diagnostics_export` in the `bundles` domain (also available through the unified
  `uni2-mcp` binary). Inputs: `output_dir` (required), exactly one of `project_dir` or
  `package_dir`, and optional `source`, `palette_mode`, `palette_file`, `label`, `language`,
  `create_zip`, `zip_path`, `overwrite`, `confirm_overwrite`.
- **Add-on menu**: each valid variation in the **Sprite Variations — Status** window has a
  **Diagnostics** button (localized label). The button writes `<selector>|<language>` to
  `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics.request`; the native `OnFrame` handler consumes
  the file and starts a low-priority background worker thread, so the game frame loop is never
  blocked while artifacts are generated. The worker exports folder-only with `paletteMode=original`
  to `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`; `OnFrame` drains
  the completed result on the game thread to log it and show a toast. A request made while an export
  is already running is consumed and ignored with a warning, and the package is never modified.
  In-game click handling, responsiveness while exporting and file pickup are **under investigation**
  (the synchronous export was replaced by the background worker; not yet verified in the running
  game here).

## Sources

- **Project** (`--project` / `project_dir`): reads all editable sprites. `source=working` (default)
  uses saved working PNG edits; `source=original` reads the original `.cg` sprites. `working` and
  `original` are the only accepted values.
- **Type B package** (`--package` / `package_dir`): the package is validated first with the same
  rules as `variation_validate` (manifest, hashes, safe paths, target restrictions, palette). The
  sprites come from the validated rebuilt `.cg` inside the package; `source` is accepted but a
  package always uses its `.cg`.

The destination (`output_dir`, and `zip_path` when given) must be outside the source project or
package folder and must not look like game `data/chrNNN` data. Output is written folder-only by
default; `--zip` / `create_zip=true` additionally archives the output folder to
`zip_path` or `<output_dir>.zip`.

## Palette modes

| Mode | Source of the palette row 0 used for CSV original colours, diagnostics and masks |
|---|---|
| `original` (default) | Stock/original row 0. For a package this is the package `palette.pal` row 0 when present, otherwise the validated source palette/embedded fallback described by the result's `palette_description` |
| `active` | Project custom palette when attached, otherwise stock/original; for a package, `palette.pal` row 0 when declared, otherwise the `.cg` embedded palette |
| `embedded` | `.cg` embedded palette at offset `0x14`, alpha forced to 255 |
| `custom` | `.pal` file passed with `--palette-file` / `palette_file`; the option is rejected for any other mode |

Palette mode only selects the reference row 0 shown in the diagnostic artifacts (original colours in
the CSV and descriptive labels). It never changes the project palette, the package or any `.cg`.

## Outputs

`label` defaults to the sanitized character name and prefixes the artifact names. `language`
selects the language of `README.txt` (`en` default, `pt-BR` or `es`).

| File | Content |
|---|---|
| `<label>_Diagnostic.pal` | Valid UNI2-IM counted `.pal` (16-byte header + one 1024-byte row + `UNI2IMPL` trailer, 1176 bytes). Used indices get distinct vivid artificial colours, unused indices are dark slate and index 0 is black. It is a diagnostic tool, not a game-ready colour scheme |
| `<label>_UsedIndices.png` | 16×16 used-index chart of all 256 indices; used cells show pixel/sprite counts and artificial hex colour |
| `<label>_DiagnosticSprites.png` | 2048px-wide overview of all sprites cropped to their non-transparent bounding box at 50% scale (nearest neighbour) with artificial colours |
| `masks/index_NNN.png` | One 1-bit mask sheet per used non-zero index (`001..254`), 4096px wide and shared height, black = pixel does not use the index, white = pixel uses it; all sprites share one crop layout |
| `<label>_IndexCounts.csv` | One row per index (256 rows): `index`, `used`, `original_r/g/b/a`, `original_hex`, `pixels`, `sprites_with_index`, `diagnostic_r/g/b`, `diagnostic_hex`; index 0 includes transparent padding |
| `layout.json` | Exact sprite layout for every mask sheet (`id`, `file`, `x`, `y`, `width`, `height`, `sourceCrop`) |
| `manifest.json` | File hashes and sizes, source palette info, character id/name, sprite count, total/opaque/transparent pixel counts, used indices and file list |
| `README.txt` | Localized explanation of every artifact and its columns |

The structured CLI `--json` and MCP result reports `output_dir`, `label`, `language`, `source_kind`,
`source_name`, `character_id`, `character_name`, `palette_mode`, `palette_file`, `palette_sha256`,
`palette_rows`, `palette_used_row`, `palette_description`, artifact relative paths, `manifest_sha256`,
`manifest_bytes`, sprite/pixel totals, `used_index_count`, `used_index_list`, `mask_count`,
`mask_files`, `mask_sheet_width`, `mask_sheet_height`, `overview_width`, `overview_height`, `files`,
`total_bytes`, and zip fields when requested.

## Safety and overwrite rules

- Diagnostics are read-only with respect to the source: no `.cg`, `.pat`, `.ha6`, project file,
  package file or gameplay data is changed. `writes_performed` (MCP) is `true` only because the
  diagnostic output folder/zip is created outside the source.
- The exporter refuses to write inside the project/package, inside `original/`, or into a path that
  looks like game `data/chrNNN` data.
- An existing non-empty output folder or existing zip is rejected unless both `overwrite=true` and
  `confirm_overwrite=true` are passed in MCP, or `--force` is passed in the CLI. Treat overwrite as
  destructive and ask the user first.
- Invalid input (both or neither source, unknown palette/source/language, `palette_file` outside
  `custom`, invalid `.pal`, invalid package) fails with an explicit error and writes nothing.

## Add-on request protocol

`menu.lua` writes the request text `<selector>|<language>` (for example
`Vatista/MyVariation|pt-BR`) to
`UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics.request`. The native add-on polls requests about
every 400 ms, consumes the request file, resolves the selector to a valid package, and calls the same
`exportPackageDiagnostics` implementation with `paletteMode=original` on a low-priority background
worker thread (the worker never calls host APIs), writing under the add-on's
`diagnostics/<Character>_<Variation>/` folder. The native `OnFrame` callback drains the completion on
the game thread, logs the result or error and shows a toast; only one export runs at a time and a
request received while an export is running is consumed and ignored with a warning. The worker
thread is joined during add-on shutdown. Unit tests cover request parsing/consumption, unknown
selectors, artifact names and README language; actual in-game menu behavior and game-loop
responsiveness are **not verified** here.

## Related

- [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md) — editable bundles and validation rules
- [MOD_BUILDING.md](MOD_BUILDING.md) — add-on menu and manual verification checklist
- [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md) — palettes and `.pal` override behavior
- [MCP_TOOLS_REFERENCE.md](MCP_TOOLS_REFERENCE.md) — full `diagnostics_export` schema
- [export-diagnostics Skill](../skills/workflows/export-diagnostics/SKILL.md)
