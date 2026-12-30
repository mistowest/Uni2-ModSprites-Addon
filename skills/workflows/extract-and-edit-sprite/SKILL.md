---
name: extract-and-edit-sprite
description: Create a project, extract sprites, edit one sprite safely and rebuild the .cg archive.
---

# Extract and edit one sprite

## Objective

Go from original `chrNNN` files to a reviewed, validated single-sprite pixel edit and a rebuilt `.cg`.

## Prerequisites

- Legally obtained original files from your own game installation, copied to a scratch folder, or a local game
  installation readable by the game discovery tools.
- `uni2-mcp` available to the agent and an empty project path outside the game folder.

## Knowledge

- `project_create` copies originals into `original/` with SHA-256 hashes, writes `project.json` and extracts
  supported sprites to `extracted/` as indexed PNG plus `metadata.json`. Facts `format-project`,
  `workflow-extraction`.
- `edits/` holds only modified sprites; reconstruction overwrites only changed image pixel bytes.
- Reconstruction outputs may not be inside `original/`, game `data/` or use `.ha6`/`.pat` extensions.
- Game discovery (`workflow-game-import`) reports `chrNNN.cg` candidates under a local UNI2 root and imports a
  selected candidate into a new project without writing to game files.
- Editable bundles (`format-sprite-bundle`) package indexed PNGs in a directory, `.zip`, `.tar` or `.tar.gz`
  for editing elsewhere and transactional re-import with manifest hash warnings and overwrite guards.

## MCP Tools

- `project_create`, `project_extract`, `project_info`, `project_integrity`
- `game_list_characters`, `game_import_character` — direct import from a game installation (alternative to copying files)
- `bundle_export`, `bundle_inspect`, `bundle_import` — portable PNG bundle transfer
- `sprite_list`, `sprite_info`, `sprite_render`, `sprite_compare`
- `sprite_export_png`, `sprite_import_png`, `sprite_edit_pixels`, `sprite_revert`
- `reconstruct_validate`, `reconstruct_verify`, `reconstruct_build`
- `format_inspect_cg_image`, `animation_check`

## Procedure

1. `project_create`: `name`, `cg_path` (plus optional `pal_path`, `pat_path`, `ha6_path`), `project_dir`,
   `extract=true`. Stop if the folder is non-empty. Alternatively call `game_list_characters` then
   `game_import_character` with a local `game_root`, `character_id` and a new `project_dir` outside the game root.
2. `sprite_list` with `editable_only=true` and optional `filter`; pick a sprite; `sprite_info` for spans and
   animation uses; `sprite_render` to view.
3. `sprite_export_png` (`indexed=true`) and edit the PNG externally, or use `sprite_edit_pixels` for small
   index-based changes. Import with `sprite_import_png`. For editing several sprites elsewhere, `bundle_export`
   to a directory/zip/tar/tgz, edit `sprites/NNNN.png`, then `bundle_inspect` and `bundle_import` (`dry_run=true`
   first when overwriting; use overwrite plus confirm flags only with user approval).
4. `sprite_compare`; `animation_check` to see whether any animation uses the edited sprite.
5. `reconstruct_validate` then `reconstruct_verify` (byte-stable round-trip required).
6. `reconstruct_build` with an explicit `output_cg_path` under your scratch output folder and
   `overwrite=false` unless replacing an existing file with authorization.

## Examples

```json
{"name": "project_create", "arguments": {"name": "Character Edit", "cg_path": "/work/chr000.cg",
  "pal_path": "/work/chr000.pal", "project_dir": "/work/project"}}
```

```json
{"name": "reconstruct_build", "arguments": {"project_dir": "/work/project",
  "output_cg_path": "/work/out/chr000.cg"}}
```

## Cautions

- Never write the rebuilt `.cg` over the game installation during editing; keep outputs separate.
- Do not pass `.ha6`/`.pat` as output targets — the tool refuses them.
- `overwrite=true` overwrites the destination `.cg`; get user approval first. Bundle export/import guards and
  game import project-location guards are enforced by the tools; do not bypass them.

## Limitations

- In-game loading of the rebuilt `.cg` is **not verified** in this environment (status *Under investigation*);
  follow the manual checklist in [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md).
- Only saved edits in `edits/` are written; unsaved working bitmaps do not exist outside the editor UI.
- Edited sprites outside writable spans are rejected; no new spans/headers are invented.

## Error Handling

- Creation fails on non-empty `project_dir` or missing `.cg`; choose a fresh folder.
- Import errors leave the previous edit state; follow the error message.
- Verification failure blocks the build; report the error rather than retrying blindly.

## Validation

- `project_integrity` ok; `sprite_compare` matches intent; `reconstruct_validate` ok;
  `reconstruct_verify` ok with `roundtrip_verified=true`; rebuilt `.cg` parseable with `format_inspect_cg`.

## References

- [SPRITE_EXTRACTION.md](../../../docs/SPRITE_EXTRACTION.md)
- [SPRITE_RECONSTRUCTION.md](../../../docs/SPRITE_RECONSTRUCTION.md)
- [PROJECT_FORMAT.md](../../../docs/PROJECT_FORMAT.md)
- [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md)
- [bundle-and-game-transfer Skill](../bundle-and-game-transfer/SKILL.md)
