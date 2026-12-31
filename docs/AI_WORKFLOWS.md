# AI Workflows

End-to-end procedures an agent can follow with the MCP tools. Each maps to a Skill under `skills/` and uses
only schema-validated tools from the shared core. Write and install steps require the user's explicit go-ahead.

## Workflow 1 — Inspect a character before editing

**Goal:** understand a character's files and pick editable sprites.

1. `knowledge_get_character` with `character_id` `chrNNN` (or read `characters/chrNNN-Name/`).
2. `character_list` to confirm IDs and folders; `character_inspect` on your own asset folder returns sizes,
   SHA-256, catalog counts and editability.
3. `project_create` with `name`, `cg_path` (plus `pal_path`/`pat_path`/`ha6_path` if not inferred from siblings)
   and an empty `project_dir`. Alternatively call `game_list_characters` on a local game root and
   `game_import_character` with `character_id`, an optional `source` candidate label/path and an empty
   `project_dir` outside the game root.
4. `sprite_list` with `editable_only=true` and optional filters; `sprite_info` for bounds, editability, files and
   `.ha6` uses; `format_inspect_cg_image` for raw structure and spans.
5. `sprite_render` with the active palette to visually inspect a candidate.

**Cautions:** copy originals only; never point the output into the game's `data/chrNNN` folder.

## Workflow 2 — Edit one sprite and rebuild

1. `sprite_export_png` (`indexed=true`) to `work/NNNN.png`.
2. Edit pixels using only palette indices; index 0 is transparent; stay inside the writable spans reported by
   `sprite_info` / `format_inspect_cg_image`. Keep the PNG 8-bit indexed.
3. `sprite_import_png` with the same `sprite_id`; the tool rejects dimension changes, non-zero pixels outside
   spans and ambiguous RGBA colours before recording the edit. For tiny changes `sprite_edit_pixels` accepts
   `changes: [{"x": .., "y": .., "index": ..}]` directly.
4. `sprite_compare` / `sprite_render` to review.
5. `reconstruct_verify` for the byte-stable round-trip and `project_integrity` for original hashes.
6. `reconstruct_build` to an explicit safe `output_cg_path` (never `original/`, `data/`, `.ha6` or `.pat`).

## Workflow 3 — Build, validate and install a variation package

1. Complete at least one saved sprite edit (existing edits can be re-imported with `bundle_import`; inspect
   first and use `dry_run=true`).
2. `variation_build` with `output_root`, variation `id` and `name`, optional `palette_override` (custom `.pal`)
   and `overwrite` if replacing. When the project has optional `csel`/`ava` templates (from `project_create`
   `csel_path`/`ava_path` or inferred from the game layout), matching battle edits are also derived into the
   optional `sprites/csel_chrNNN.cg`/`sprites/ava_chrNNN.cg` assets.
3. `variation_validate` on `<output_root>/<CharacterFolder>/<Name>`.
4. Optionally `variation_list` against `<uni2_im_root>` (returns installed variations and backups).
5. Install with `variation_install` (`confirm=true` only after the user authorizes it; `overwrite=true` replaces
   an existing folder after making a backup). `variation_restore_backup` needs `backup_dir`, `uni2_im_root` and
   `confirm=true`.
6. For in-game use with the add-on, confirm `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}`
   is installed. The add-on generates a selectable `<Variation>.pal` under `UNI2-IM/Palettes/<CharacterFolder>/` for
   each valid package; choose that palette in the normal in-game palette menu to activate the matching variation
   for that side. In battle the add-on swaps the package `chrNNN.cg` in memory through a shadow palette owner; no
   `.cg` is written to `UNI2-IM/Mods/`. Stock/foreign/empty selections keep the original sprites, selection/lobby
   previews always stay original, and each P1/P2 side follows its own active palette. Open
   `F1 -> Mod -> Sprite Variations — Status` for the read-only package/palette/hook/battle/collision status view,
   the `Enabled` toggle and **Refresh packages**; no game restart is needed. Leave and re-enter the match after
   switching if it was already loaded. In the same menu, **Diagnostics** exports a diagnostics folder for a valid
   variation.
7. For local distribution, drop the package (or a zip of it) into `inbox/` and run the Mod assembly
   (`tools/assemble_mod.py` / `uni2-mod` target); see [MOD_BUILDING.md](MOD_BUILDING.md).

**Limitation:** in-game appearance/selection and shadow palette owner rendering have not been verified in the
running game in this environment. Use the manual in-game checklist in [MOD_BUILDING.md](MOD_BUILDING.md).

## Workflow 4 — Batch edit a character

1. Inspect metadata for all editable sprites (`sprite_list` + `sprite_info` for candidates).
2. Export a bundle (`bundle_export`: directory, `.zip`, `.tar` or `.tar.gz`/`.tgz`, optionally `sprite_ids`
   or `only_modified=true`) or individual sprites (`sprite_export_png`, `indexed=true`) and apply deterministic
   pixel edits offline with a script that reads indexed PNGs and writes edited indexed PNGs using only existing
   palette indices.
3. Run `bundle_inspect` to record manifest hash warnings, then `bundle_import` with `dry_run=true` followed by
   the real import; or import each edited PNG with `sprite_import_png`. Overwrite/confirm flags are required to
   replace or remove existing edits; failures leave previous edits untouched.
4. Validate with `reconstruct_validate` / `reconstruct_verify` and build one variation package.

## Workflow 5 — Sandboxed Lua analysis

1. `script_lua_capabilities` to confirm Lua support, API and limits.
2. `script_lua_run` with `script_text` or `script_path` is read-only: inspect sprites, palette summaries and
   flags, log results. No file writes.

## Workflow 6 — Assemble the Mod with new packages

1. Collect validated packages in `inbox/` (folders or zips).
2. Build and verify the hybrid add-on (`uni2_modsprites_addon` target, `tools/verify_addon.py`), then run
   `tools/build_mod.ps1` on Windows or `python3 tools/assemble_mod.py --addon-dir <staged> --inbox inbox
   --out dist/... --cli build/uni2-sprite` elsewhere.
3. Review the printed summary, warnings (`no packages`) and `BUILD_INFO.json` (add-on hashes and package layout).
4. Verify staging with `uni2-sprite package list --root <out>/UNI2-IM`.

## Workflow 7 — Import a character directly from the game installation

Skill: `bundle-and-game-transfer`.

1. `game_list_characters` with `game_root` (and `include_hashes=true` when hashes matter) scans `<root>/chrNNN`,
   `<root>/data/chrNNN` and `<root>/UNI2-IM/Packs/*/data/chrNNN`; `UNI2-IM/`, `Packs/`, `data/` or a direct
   `chrNNN` folder are also accepted. Only folders containing `chrNNN.cg` are reported; missing optional
   `.pal`/`.pat`/`.ha6` files are tolerated.
2. Review `candidates[]`: each entry has `source` (`data`, `pack:<name>` or `custom`),
   `relative_directory`, availability flags, sizes and optional `cg_sha256`.
3. Call `game_import_character` with `game_root`, `character_id`, an empty `project_dir` outside the game root,
   and optional `name`, `source` (label, relative path or absolute candidate folder), `palette_path` and
   `extract` (default `true`). Without `source`, the `data` candidate is preferred.
4. Confirm `game_data_modified=false` and the source in the result, then continue editing or export a bundle.

**Cautions:** game files are read-only; projects inside the game root, `data/chrNNN` or `UNI2-IM` are refused.

## Workflow 8 — Export, edit elsewhere and re-import a sprite bundle

Skill: `bundle-and-game-transfer` (details in [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md)).

1. `bundle_export` with `project_dir` and a new `output_path`; choose `format` (`directory`, `zip`, `tar`,
   `tar.gz`/`tgz`) or let the path extension decide. Optional `sprite_ids`, `only_modified=true` and
   `include_palette=false` narrow the bundle. Existing output requires `overwrite=true` and
   `confirm_overwrite=true` (never game or `original/` paths).
2. Move the bundle to the other machine and edit `sprites/NNNN.png` with an indexed-PNG editor, keeping
   dimensions, palette indices and writable spans. Edit `palette/palette.pal` only if the bundle should carry a
   different palette for review/distribution: on import a declared palette is authoritative and switches the
   project palette (`palette_applied`); without a declared palette, consistent PLTE differences at used indices
   are captured when the project palette is stock.
3. `bundle_inspect` to verify the bundle structure and see `modified_since_export` / manifest hash warnings
   for externally edited PNGs.
4. `bundle_import` with `dry_run=true` to preview `edited_ids`, `reverted_ids`, `unchanged_ids`,
   `changed_pixels`, `palette_present`, `palette_applied` and `writes_performed`; then call `bundle_import` again
   without `dry_run` to apply (including the declared or captured target palette).
   If an existing saved edit would be replaced or removed, the call is refused until `allow_overwrite=true`
   and `confirm_overwrite=true` are both supplied.
5. Run `project_integrity`, `sprite_compare` and `palette_project_info`, then `reconstruct_verify` and
   variation packaging (use `palette_override` or the exact palette row needed for the re-built package), or
   export the updated bundle again.

**Cautions:** bundle import validates every entry before writing, runs the palette pre-pass before RGBA
mapping, rejects `palette_mismatch` / `palette_inconsistent` and mismatched character ids,
traversal/duplicate/symlink/encrypted entries, ZIP64 and unsafe gzip data, rolls back edits and palette on write
failure, and never modifies game files or `.ha6`/`.pat`.

## Workflow 9 — Validate every sprite of a bundle before importing

Skill: `validate-bundle` (rules, issue codes and per-sprite fields in `skills/workflows/validate-bundle/SKILL.md`
and [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md)).

1. Run `bundle_validate` (CLI `uni2-sprite bundle validate --project DIR --bundle PATH [--format F]
   [--accept-rgba] [--json]`) against the target project. It is read-only (`writes_performed=false` /
   `writesPerformed=false`) and reports every issue instead of stopping at the first failure.
2. Review bundle-level issues (`archive_invalid`, `duplicate_entry`, `unexpected_entry`, `manifest_missing`,
   `manifest_invalid`, `character_mismatch`, `no_sprites`, `palette_*`) and then each `sprites[]` entry:
   dimensions, colour type/bit depth, `outside_span_nonzero`, `semi_transparent_pixels`, unmatched/ambiguous RGBA
   colours and samples, `representable` and `changed_pixels`.
3. Fix the source sprites or bundle for every `error` issue (the `manifest_size_mismatch` and
   `manifest_hash_mismatch` warnings do not block import); use the reported coordinates and colour samples to
   locate pixels outside stored alignment spans, colours that are not an exact index of the target palette, or
   palette issues (`palette_mismatch` against a declared palette, `palette_inconsistent` across sprites).
4. Re-run `bundle_validate` until `valid=true`, `error_count=0` and `invalid_sprite_count=0`, then follow
   Workflow 8 (`bundle_inspect` → `bundle_import --dry-run` → `bundle_import`).

**Cautions:** validation checks the bundle against one project's `.cg`; it never modifies project, bundle or game
files, runs the palette pre-pass read-only (reporting `palette_mismatch` / `palette_inconsistent` without
switching the project palette) and does not validate `.pat`/`.ha6` (bundles cannot contain them). Passing
validation is not in-game validation.

## Workflow 10 — Export AI-oriented palette diagnostics

Skill: `export-diagnostics` (outputs, palette modes and safety in [DIAGNOSTICS_EXPORT.md](DIAGNOSTICS_EXPORT.md)).

1. Choose a read-only source, exactly one of `project_dir` or `package_dir`, and a new `output_dir` outside the
   source and game data.
2. Choose `palette_mode` (`original` default, `active`, `embedded` or `custom` with `palette_file`), optional
   `source` (`working` / `original`, default `working`), `label`, `language` (`en`, `pt-BR`, `es`) and optional
   `create_zip` / `zip_path`.
3. Call `diagnostics_export` (CLI `uni2-sprite diagnostics export (--project DIR | --package DIR) --out DIR
   [--palette original|active|embedded|custom] [--palette-file FILE.pal] [--zip] [--force] [--json]`) or press
   **Diagnostics** for a valid variation in the add-on's **Sprite Variations** menu (folder-only export under
   the add-on's `diagnostics/<Character>_<Variation>/` with the original palette, generated on a background worker
   thread without blocking the game; the log/toast reports completion).
4. Review `<label>_UsedIndices.png`, `<label>_DiagnosticSprites.png`, `<label>_IndexCounts.csv`, the counted
   `<label>_Diagnostic.pal`, `masks/index_NNN.png`, `layout.json`, `manifest.json` and `README.txt`. Use
   `used_index_list`, `mask_files` and `palette_description` / `palette_rows` to see which indices back a sprite
   and which palette row is visualised.
5. Re-run with another palette mode without modifying the source. Existing non-empty output is refused unless
   overwrite is confirmed (`overwrite=true` + `confirm_overwrite=true` in MCP, `--force` in CLI); writing into
   the source or game `data/chrNNN` paths is never allowed.

**Cautions:** diagnostic exports contain derived sprite renders and palette indices from game content; keep them
outside the repository and do not redistribute them blindly. Add-on menu clicking, the `diagnostics.request`
consumption, non-blocking background export and the `diagnostics/` output folder remain under investigation until
manually checked in the real game.

## Guardrails for every workflow

- Never write into the game folder except a user-confirmed `variation_install` target under `UNI2-IM/Palettes/`.
- Diagnostics export (`diagnostics_export` and the add-on **Diagnostics** button) reads its source read-only and
  writes only to the explicit output folder/zip outside the source and game data; non-empty outputs require
  overwrite plus confirmation.
- Game discovery/import is read-only for game files and refuses project folders inside the game root,
  `data/chrNNN` or `UNI2-IM`.
- Bundle export/import refuses game/original paths; existing outputs and existing edits require explicit
  overwrite + confirm flags (`overwrite`/`allow_overwrite` + `confirm_overwrite`).
- Never ask for or expose credentials; the servers make no network calls.
- Report tool errors verbatim; do not work around a rejected import or validation failure.
- Keep claims honest: automated tests, add-on unit/smoke tests and PE verification are not in-game validation.
