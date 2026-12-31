---
name: character-chr019-tsurugi
description: Edit, validate and package real sprites for Tsurugi (chr019) using verified automated pipeline facts.
---

# Tsurugi (chr019) — character Skill

## Objective

Edit indexed sprites of **Tsurugi** (`data/Tsurugi/chr019.cg` from your own legal copy of the game), rebuild the
`.cg` without touching `.ha6`/`.pat`/gameplay data, and produce a validated Type B variation package with
manifest format 2 that the native UNI2-IM add-on renders in battle through an in-memory shadow palette owner
while its generated palette is active for that side; selection, character select and lobby stay original.

## Prerequisites

- Local, legally obtained game files copied to your workspace: `chr019.cg` (required) and optionally
  `chr019.pal`, `chr019.pat`, `chr019.ha6`, plus optional `csel`/`ava` templates
  (`data/_csel/csel_chr019.cg`, `grpdat/Network/new/avater/ava_chr019.cg`) when derived assets are wanted.
- `uni2-sprite` and `uni2-mcp` built or installed from a release.
- An empty project folder outside the game directory.
- An MCP client connected to `uni2-mcp` (see [MCP_INSTALLATION.md](../../../docs/MCP_INSTALLATION.md)).

## Knowledge

Fact `character-chr019` (classification: **Confirmed by automated test**):

- Tsurugi (chr019) 75895592 byte .cg with 748 images (748 editable), 1000 sequences, 130 palette rows; automated pipeline passed.
- Folder: `Tsurugi`; images: 748 (editable: 748); sequences: 1000;
  palette rows: 130; pixel bytes: 75381760.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds:
  0); invalid `.cg` references: 0.
- No-edit round-trip byte-identical: true; representative edit
  `402:396_000` changed ? pixel(s) / ? byte(s); package valid:
  ?.
- In-game status: **Under investigation** — the game was not run during automated validation. Keep this status
  unless a manual test is recorded (see the manual checklist in
  [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md)).

| Original file | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr019.cg` | 75895592 | `55b8d6f4cf3b7471f0241987c7939a5c6605d8daf1c166b20d1abb601ca2b259` |
| `chr019.pal` | 133136 | `3006893ed38d972ff2d317c6b1502b19f7be3de9dbe9727c49a3550e8eb0599a` |
| `chr019.pat` | 4172286 | `8609d8e74e54a93a29d1027b9a544a197ea96834f7032b33d933f3590181b5e2` |
| `chr019.ha6` | 416719 | `b78678ab7cde763c73c1cad78d2fe47395036e8ee999dabb59039f623c731279` |

Fact `limitation-chr019-ingame` documents the pending manual in-game checks.

## MCP Tools

- `character_inspect`, `character_list` — locate and summarize the character files (read-only)
- `project_create`, `project_info`, `project_extract`, `project_integrity` — workspace setup
- `sprite_list`, `sprite_info`, `sprite_render`, `sprite_compare` — inspect sprites (read-only)
- `sprite_export_png`, `sprite_import_png`, `sprite_edit_pixels`, `sprite_revert` — edit indexed pixels
- `format_inspect_cg`, `format_inspect_cg_image`, `animation_list`, `animation_sprites`, `animation_check`
- `bundle_export`, `bundle_import`, `bundle_inspect` — portable PNG bundles (directory, zip, tar, tar.gz)
- `game_list_characters`, `game_import_character` — import file copies directly from a game installation
- `reconstruct_validate`, `reconstruct_verify`, `reconstruct_build` — rebuild and verify `.cg`
- `variation_build`, `variation_validate`, `variation_install` — Type B package workflow
- `knowledge_get_character`, `knowledge_get_limitations`, `knowledge_search` — evidence lookup

## Procedure

1. Call `knowledge_get_character` with `character_id` `chr019` and read the recorded facts.
2. Call `character_inspect` on your own `chr019` files to confirm sizes, SHA-256 and `inPlaceSafe`.
3. Create the project with `project_create` (`cg_path` = your `chr019.cg` plus optional `.pal/.pat/.ha6` and
   optional `csel_path`/`ava_path` templates, `extract=true`, empty `project_dir` outside the game directory),
   or import the file copies directly with `game_list_characters` + `game_import_character` (`character_id`
   `chr019` and a new `project_dir` outside the game root; optional `source` selects a pack/custom candidate,
   csel/ava templates are inferred when the game folder layout is present).
4. `sprite_list` with `editable_only=true` (optionally `filter`) to choose a sprite; inspect it with `sprite_info`
   and `sprite_render`.
5. For single sprites use `sprite_export_png` (`indexed=true`), paint using only palette indices inside writable
   spans (index 0 is transparent), and `sprite_import_png`. For external batch editing, use `bundle_export`
   (`directory`, `zip`, `tar`, `tar.gz`/`tgz`), edit the indexed `sprites/NNNN.png` files in place, then
   `bundle_inspect` and `bundle_import` (use `dry_run=true` first; overwrite guards apply). Never change dimensions.
6. `sprite_compare` to review; `animation_check` to see whether the edited sprite is referenced by `.ha6`.
7. `reconstruct_validate` then `reconstruct_verify` (round-trip must pass).
8. `variation_build` into an output root with a unique variation `id`/`name` and optional `palette_override`
   (writes manifest format 2, deriving optional `csel`/`ava` assets from project templates); run
   `variation_validate` on the produced package. The add-on generates a selectable
   `Palettes/<Character>/<Variation>.pal` palette and, only while that palette is active for a side in battle,
   swaps the rebuilt battle `.cg` in memory through a shadow palette owner (no `.cg` is written to `Mods/`;
   selection and lobby previews stay original, and P1/P2 resolve per side).
9. Only with explicit user confirmation, `variation_install` with `confirm=true` into the UNI2-IM root.
   Otherwise drop the package into the Mod `inbox/` (see [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md)).

## Examples

```json
{
  "name": "project_create",
  "arguments": {
    "name": "Tsurugi Edit",
    "cg_path": "/work/chr019.cg",
    "pal_path": "/work/chr019.pal",
    "project_dir": "/work/character-chr019-tsurugi"
  }
}
```

```json
{
  "name": "variation_build",
  "arguments": {
    "project_dir": "/work/character-chr019-tsurugi",
    "output_root": "/work/packages",
    "id": "chr019-variant",
    "name": "Tsurugi Variant"
  }
}
```

## Cautions

- Never point `reconstruct_build` or package outputs into the game's `data/` folder or into the project's
  `original/` folder; never edit `.ha6`, `.pat` or gameplay files.
- Keep the 8-bit indexed PNG palette intact. Import rejects non-zero pixels outside stored spans and
  dimension changes; do not rasterize to RGBA unless you intentionally use `accept_rgba`.
- `variation_install` writes into UNI2-IM's `Packs/ModSprites/` folder and requires `confirm=true`; ask the
  user first, and let the tool create its backup when overwriting. The add-on generates the matching
  selectable palette under `UNI2-IM/Palettes/<Character>/<Variation>.pal` and never overwrites unrelated palettes.
- `bundle_export` and `bundle_import` refuse game/original paths; replacing existing output or existing edits
  needs explicit overwrite + confirmation flags. Bundle import validates every entry before writing, reports
  warnings for PNGs modified outside the manifest hashes, and switches the project palette when a declared
  `palette/palette.pal` or consistent indexed-PNG palette capture is present (`palette_applied`).

## Limitations

- Only typeId 0, 8bpp, inline-span images with no overlapping/out-of-bounds spans are editable; this
  character's audit reports 0 unsupported images.
- Type B packages use manifest format 2 (`sprites[]` holds `{id, width, height}` metadata); legacy format 1
  packages with edited PNGs remain readable for validation and migration.
- Pixels outside stored spans are implicit transparency and cannot be painted.
- In-game selection and rendering are **not verified** in this environment. The modification appears only in
  battle (in-memory shadow palette owner) for each side whose generated palette is active; selection, character
  select, lobby and picker previews always show original sprites, and P1/P2 can wear different variations of the
  same character.
- `.ha6`/`.pat` are read-only; animation names are previews and may use Shift-JIS.

## Error Handling

- `project_integrity` failure means an original copy changed: stop and recreate the project from fresh copies.
- `sprite_import_png` errors (dimensions, outside spans, colour not in palette) are rejections; fix the PNG and
  retry — no partial edits are saved.
- `reconstruct_verify` or `variation_validate` failures block packaging: report the error verbatim.
- `variation_install` without `confirm=true` is refused by design.

## Validation

- `project_integrity` OK; `reconstruct_validate` OK; `reconstruct_verify` OK (byte-stable round-trip).
- `variation_validate` on the built package reports valid.
- Expected reference numbers for an unedited copy: 748 images (748 editable),
  1000 sequences, 130 palette rows.

## References

- [Character documentation](../../../characters/chr019-Tsurugi/CHARACTER.md)
- [Validation report](../../../characters/chr019-Tsurugi/VALIDATION_REPORT.md)
- [Compatibility matrix](../../../docs/CHARACTER_COMPATIBILITY.md)
- [Format support](../../../docs/FORMAT_SUPPORT.md)
- [Reconstruction rules](../../../docs/SPRITE_RECONSTRUCTION.md)
- Knowledge facts: `character-chr019`, `limitation-chr019-ingame`
