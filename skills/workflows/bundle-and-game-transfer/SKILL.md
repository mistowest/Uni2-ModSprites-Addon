---
name: bundle-and-game-transfer
description: Import a character directly from a game installation, export editable PNG bundles, edit them elsewhere and re-import them safely.
---

# Bundle and game transfer

## Objective

Bring stock character files from a local UNI2 installation into a project, move editable sprites between
machines as a directory, `.zip`, `.tar` or `.tar.gz`/`.tgz` bundle, edit the indexed PNGs externally and
re-import the bundle without touching original or game files.

## Prerequisites

- A legally installed local UNI2 game folder (or an extracted `data/chrNNN` folder) readable by the tools.
- `uni2-sprite` or `uni2-mcp` built/installed from a release.
- A scratch destination outside the game root for projects and exported bundles.
- An image editor that preserves 8-bit palette-indexed PNGs when editing bundle sprites.

## Knowledge

- `game_list_characters` scans `<root>/chrNNN`, `<root>/data/chrNNN` and `<root>/UNI2-IM/Packs/*/data/chrNNN`;
  `UNI2-IM/`, `Packs/`, `data/` or a direct character folder can also be passed as root. Only folders with
  `chrNNN.cg` are reported and optional `.pal`/`.pat`/`.ha6` files may be missing. Fact `workflow-game-import`.
- Candidates are labeled `data`, `pack:<name>` or `custom`. `game_import_character` copies
  the selected candidate into a new project, applies an optional custom palette and extracts sprites by default;
  it refuses project folders inside the game root, `data/chrNNN` or `UNI2-IM`.
- A bundle is a directory or archive (`.zip`, `.tar`, `.tar.gz`/`.tgz`) with `manifest.json`, indexed
  `sprites/NNNN.png` files and optional `palette/palette.pal`. Fact `format-sprite-bundle`.
- Export can include all editable sprites, selected `sprite_ids` or only modified sprites, with or without the
  palette. Import validates the manifest, character id, archive CRCs, safe paths, PNG structure and spans in
  memory before changing `edits/`, and rolls back on write failure.
- Manifest hashes detect PNGs edited outside the tool as a warning (not a rejection). Import updates `edits/`
  transactionally: untouched bundle sprites revert matching edits, changed sprites overwrite existing edits
  only with explicit overwrite confirmation.
- Palette capture on import: a declared `palette/palette.pal` is authoritative and its PLTE colours must match
  indexed PNGs at used indices 1..255. Without a declaration, if the project still uses the stock palette, PLTE
  differences at used indices 1..255 are captured and must be consistent across all sprites. Index 0 and
  unused indices are ignored. Differing PNG palettes or a custom-project mismatch are rejected
  (`palette_mismatch` / `palette_inconsistent`). A declared or captured palette switches the project to that
  custom palette before edits are normalized (`palette_applied=true`; dry-run is safe and
  `writes_performed` includes palette changes). RGBA PNGs map against the declared/captured target palette.
- Archives reject traversal paths, duplicates, symlinks, encryption, unsupported compression, ZIP64, malformed
  CRCs, multi-member gzip and trailing gzip data.
- `bundle validate` / `bundle_validate` checks the same rules read-only against the project and reports every
  issue per sprite; see the `validate-bundle` Skill (`../validate-bundle/SKILL.md`) for the complete rule and
  issue-code tables. Use it before `bundle_import` and fix reported sprite issues at the source.

## MCP Tools

- `game_list_characters`, `game_import_character` — discover candidates and create a project from game files
- `bundle_export`, `bundle_validate`, `bundle_inspect`, `bundle_import` — export, fully validate, inspect and
  re-import editable bundles
- `project_info`, `project_integrity`, `sprite_list`, `sprite_compare` — verify project state
- `palette_project_info` — confirm the project palette after import (declared/captured palette applied, or stock unchanged)

## Procedure

1. Call `game_list_characters` with `game_root` to find the target `character_id` and candidate sources.
   Request `include_hashes=true` if you want to record `.cg` hashes.
2. Call `game_import_character` with `game_root`, `character_id`, an empty `project_dir` outside the game
   folder, and optional `name`, `source` (label, relative path or absolute candidate directory), `palette_path`
   and `extract`. The tool records the selected source and never modifies game files.
3. Call `bundle_export` with `project_dir` and a new `output_path` (or `format` explicitly set to `directory`,
   `zip`, `tar`, `tar.gz` or `tgz`; `sprite_ids`/`only_modified` select a subset; `include_palette=false`
   omits the custom palette). Existing files or non-bundle directories require both `overwrite=true` and
   `confirm_overwrite=true`.
4. Move the bundle to another machine and edit `sprites/NNNN.png` with an indexed-PNG editor. Keep dimensions
   and palette indices; index 0 is transparent and non-zero pixels must stay inside stored spans.
5. Call `bundle_validate` on the edited bundle (read-only): require `valid=true` and
   `invalid_sprite_count=0`, or fix every reported issue from the per-sprite `issues[]` (diagnostics include
   RGBA colours, outside-span coordinates and write-probe failures). Then call `bundle_inspect`; keep the
   returned `modified_since_export` warning as a record that PNGs changed after export, and review any other
   warnings.
6. Call `bundle_import` with `dry_run=true` first and check `edited_ids`, `reverted_ids`, `unchanged_ids` and
   `changed_pixels`. Then call `bundle_import` for real. If existing edits would be replaced or removed, the
   call is refused until `allow_overwrite=true` and `confirm_overwrite=true` are both supplied.
7. Run `project_integrity`, `sprite_compare` on edited sprites and `palette_project_info`, then continue to
   `reconstruct_verify` and variation packaging when desired.

## Examples

```json
{"name": "game_import_character", "arguments": {"game_root": "/games/UNI2", "character_id": "chr000",
  "project_dir": "/work/character", "source": "data"}}
```

```json
{"name": "bundle_export", "arguments": {"project_dir": "/work/character",
  "output_path": "/work/character-bundle.zip", "format": "zip", "only_modified": true}}
```

```json
{"name": "bundle_import", "arguments": {"project_dir": "/work/character",
  "bundle_path": "/work/character-bundle.zip", "dry_run": true}}
```

CLI equivalents:

```bash
uni2-sprite game list --root /games/UNI2 --hashes
uni2-sprite game import --root /games/UNI2 --character chr000 --out /work/character
uni2-sprite bundle export --project /work/character --out /work/bundle.zip --format zip
uni2-sprite bundle validate --project /work/character --bundle /work/bundle.zip --format zip
uni2-sprite bundle inspect --bundle /work/bundle.zip
uni2-sprite bundle import --project /work/character --bundle /work/bundle.zip --dry-run
uni2-sprite bundle import --project /work/character --bundle /work/bundle.zip
```

## Cautions

- Never create the project or export bundle inside the game directory, a `data/chrNNN` folder or
  `UNI2-IM/`; the tools refuse those targets, and you should not work around the refusal.
- Bundle import applies a declared or captured indexed palette to the project as a side effect
  (`palette_applied=true`); if you want to keep the current project palette, export with `include_palette=false`
  and keep PNG PLTE colours equal to the project palette, or clear/update the project palette deliberately.
- `overwrite`, `allow_overwrite` and `confirm_overwrite` are destructive-adjacent choices; obtain explicit
  user consent before passing them.
- Never commit exported PNGs or bundles containing game art to the repository.

## Limitations

- Only 8-bit indexed PNGs are accepted by default; RGBA PNGs require `accept_rgba=true` and must map exactly to
  active palette indices. Dimension changes and non-zero pixels outside stored spans are always rejected.
- ZIP archives are written stored or deflated and read without ZIP64 or encryption; encrypted, multi-disk,
  symlink and unsupported-method archives are rejected. TAR reading supports ustar-style headers without links.
- Missing optional `.pal`/`.pat`/`.ha6` files are tolerated during game discovery; game scanning reports only
  folders containing `chrNNN.cg` and does not scan arbitrary archive formats.
- In-game loading and rendering of imported/re-imported sprites are **not verified** in this environment
  (status *Under investigation*); use the manual checklist in [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md).

## Error Handling

- `game_list_characters` reports "does not exist" or no characters for an invalid root; pass the actual
  installation folder or a `data`/character folder.
- `game_import_character` refuses unknown `source` values and project paths inside game folders; pick a fresh
  external directory or one of the parenthesized candidate labels from the listing.
- `bundle_inspect`/`bundle_import` errors name the rejected archive feature or entry; do not patch archives by
  hand to bypass validation. Re-export from a clean project and edit again.
- An overwrite refusal on `bundle_import` means the bundle would replace or remove a saved edit; review the
  dry-run result and ask the user before using both overwrite flags.
- `palette_mismatch` / `palette_inconsistent` (import or `bundle_validate`): indexed PNG PLTE colours disagree
  with the declared palette or project custom palette, or sprites disagree with each other. Re-export the
  sprites with one consistent palette or include a matching `palette/palette.pal`; do not mix palettes.
- A failed import leaves previous edits intact; fix the bundle or PNG and retry.

## Validation

- `game_import_character` reports `game_data_modified=false` and the project opens with `project_info`.
- `bundle_validate` returns `valid=true`, `error_count=0`, `invalid_sprite_count=0` and
  `writes_performed=false`.
- `bundle_inspect` returns the expected `format`, `character_id`, `png_count`, `palette_included` and any
  `modified_since_export` warning.
- `bundle_import` dry-run and real run agree on edited/reverted/unchanged counts and `palette_applied`;
  `project_integrity` passes; `palette_project_info` shows the declared/captured custom palette when
  `palette_applied=true` (otherwise the palette is unchanged).
- In-game status remains *Under investigation* until a manual in-game test is recorded.

## References

- [PROJECT_FORMAT.md](../../../docs/PROJECT_FORMAT.md)
- [BUNDLE_TRANSFER.md](../../../docs/BUNDLE_TRANSFER.md)
- [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md)
- [MCP_TOOLS_REFERENCE.md](../../../docs/MCP_TOOLS_REFERENCE.md)
- [SECURITY.md](../../../docs/SECURITY.md)
- [validate-bundle Skill](../validate-bundle/SKILL.md)
