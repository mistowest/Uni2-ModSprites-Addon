---
name: indexed-png-workflow
description: Export, edit and re-import 8-bit indexed PNGs without losing UNI2 palette indices.
---

# Indexed PNG workflow

## Objective

Edit sprite art with external tools while preserving the exact palette indices required by the `.cg` format.

## Prerequisites

- A project with extracted sprites.
- An image editor that reads/writes 8-bit palette-indexed PNG without quantizing or reordering colours (for
  example Aseprite, GIMP in indexed mode, or scripted Pillow with mode `P`).
- Knowledge of the sprite's writable spans (`sprite_info`).

## Knowledge

- Working PNGs are exported as colour type 3 (indexed) with a 256-entry palette; the PNG palette maps
  1:1 to UNI2 palette indices. Fact `workflow-editing`.
- Import compares indices, not RGBA colours; an RGBA import requires an exact unique colour match and is
  rejected on ambiguity (`accept_rgba=true` only).
- Index 0 is transparent. Pixels outside stored spans are implicitly 0 and may not be set to non-zero.
- `edits/` stores only edited PNGs plus the edit index; originals stay intact in `original/`.
- For editing many sprites elsewhere, `bundle_export` writes the same indexed PNGs (`sprites/NNNN.png`) into a
  directory or `.zip`/`.tar`/`.tar.gz`/`.tgz` bundle with a hashed `manifest.json`; `bundle_inspect` flags PNGs
  changed outside the tool as a warning and `bundle_import` validates all entries before updating `edits/`
  (fact `format-sprite-bundle`).

## MCP Tools

- `sprite_info`, `sprite_render`, `sprite_compare` — inspect and review
- `sprite_export_png`, `sprite_import_png` — indexed PNG round-trip
- `bundle_export`, `bundle_inspect`, `bundle_import` — portable multi-sprite PNG bundles
- `sprite_revert` — remove an edit
- `project_integrity`, `reconstruct_verify` — validate after import

## Procedure

1. `sprite_info` for the target sprite; note dimensions, bounds and writable spans.
2. `sprite_export_png` with `indexed=true` to a working path (for RGBA previews use `indexed=false`).
3. Open the indexed PNG; keep mode `P` with 256 entries. Paint with existing indices only; do not convert to
   RGB/RGBA and back unless you verify the exact palette mapping.
4. Save as 8-bit indexed PNG, same dimensions.
5. `sprite_import_png` with the project dir, sprite id and PNG path. The tool rejects dimension changes,
   non-zero pixels outside spans, out-of-range indices and ambiguous colours.
6. `sprite_compare` to confirm changed pixels; `reconstruct_verify` to confirm the rebuilt `.cg`.
7. To edit several sprites outside the project, `bundle_export` to a scratch directory/zip/tar/tgz, edit
   `sprites/NNNN.png` in place, `bundle_inspect`, then `bundle_import` (preview with `dry_run=true`; both
   overwrite flags are needed to replace or remove existing edits).

## Examples

```json
{"name": "sprite_import_png", "arguments": {"project_dir": "/work/character", "sprite_id": 8,
  "png_path": "/work/sprite8_edited.png"}}
```

External editor round-trip in the desktop editor uses the same rule: working PNG in `automation/`, import
via the dedicated action.

## Cautions

- Palette alpha in the exported PNG is opaque; do not use PNG alpha to cut out art — use index 0.
- Re-quantizing (reducing colours, blurring, anti-aliasing) breaks exact indices and is normally rejected.
- Do not edit the PNG palette colours to change game colours; use a project palette or package `palette.pal`.
- Bundles keep the project palette on import; a carried `palette/palette.pal` is reported, not applied.
  Never point bundle exports at the game directory or `original/`, and confirm overwrite flags with the user.

## Limitations

- In-game rendering of edited sprites has **not been verified** in this environment (status *Under investigation*).

- Only 8-bit palette-indexed PNGs are accepted by default; 16-bit, grayscale, interlaced variants with
  unsupported layouts and RGB PNGs are rejected unless `accept_rgba=true` for exact RGBA matching.
- Pixels outside spans cannot be added; sparse-span sprites cannot gain art outside their rectangles.

## Error Handling

- Rejection with dimension mismatch: re-export from the project and edit in place.
- Rejection for non-zero pixel outside spans: erase with index 0 or choose a writable area.
- Rejection for ambiguous RGBA: switch to indexed PNG export.
- After any failure no edit is recorded; previous saved edit (if any) remains.

## Validation

- `sprite_compare` reports the expected changed pixel count.
- `reconstruct_verify` passes with a byte-stable round-trip.
- `project_integrity` confirms originals untouched.

## References

- [PROJECT_FORMAT.md](../../../docs/PROJECT_FORMAT.md)
- [EDITOR_GUIDE.md](../../../docs/EDITOR_GUIDE.md)
- [FORMAT_SUPPORT.md](../../../docs/FORMAT_SUPPORT.md)
- [bundle-and-game-transfer Skill](../../workflows/bundle-and-game-transfer/SKILL.md)
