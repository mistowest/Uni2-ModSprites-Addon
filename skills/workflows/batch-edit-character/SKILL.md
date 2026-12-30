---
name: batch-edit-character
description: Edit many sprites of one character deterministically, validate once and package the result.
---

# Batch edit a character

## Objective

Apply one consistent change to several sprites of a character (for example a costume recolour or a
procedurally drawn detail) with per-sprite validation and a single final package.

## Prerequisites

- A project with extracted sprites and, ideally, writable-span info per target sprite.
- A deterministic offline script (Python/Pillow) that reads indexed PNGs and writes 8-bit indexed PNGs using
  existing palette indices.

## Knowledge

- Every target must be editable (`typeId 0`, 8bpp, inline spans, no overlaps) and changes must stay inside
  writable spans; index 0 is transparent.
- Batch imports should be transactional per sprite: a rejected PNG leaves that sprite unchanged. Record the
  list of intended sprite IDs and review each result. A bundle (`format-sprite-bundle`) performs the same
  indexed-PNG round-trip in one manifest-hashed directory or `.zip`/`.tar`/`.tar.gz`, validates all entries
  before writing and applies edits transactionally; inspect with `bundle_inspect` and preview with
  `bundle_import` `dry_run=true`.
- Automated tests cover this pipeline; in-game appearance has **not been verified**.

## MCP Tools

- `sprite_list`, `sprite_info`, `format_inspect_cg_image`
- `sprite_export_png`, `sprite_import_png`, `sprite_edit_pixels`, `sprite_compare`, `sprite_revert`
- `bundle_export`, `bundle_inspect`, `bundle_import`
- `reconstruct_verify`, `reconstruct_validate`, `project_integrity`
- `variation_build`, `variation_validate`
- `animation_sprites`, `animation_check`

## Procedure

1. `sprite_list` (`editable_only=true`) and select target IDs; for each, `sprite_info` to record dimensions, spans
   and animation references.
2. Export the targets with `sprite_export_png` (`indexed=true`) into a working folder, or export a bundle with
   `bundle_export` (`sprite_ids` or `only_modified`, format `directory`/`zip`/`tar`/`tar.gz`/`tgz`) and edit
   `sprites/NNNN.png` in place.
3. Run the offline script to write edited indexed PNGs; check it preserves dimensions and only uses
   palette indices. Inspect writable spans with `format_inspect_cg_image` if planning larger art. For a bundle,
   run `bundle_inspect` afterwards to review manifest-hash warnings.
4. For each edited PNG, call `sprite_import_png`; collect errors. A rejection must not be ignored. For a bundle,
   call `bundle_import` with `dry_run=true`, review counts/IDs, then import (overwrite/confirm flags are
   required to replace or remove existing edits).
5. `sprite_compare` on a sample (or all) targets to confirm expected change counts/boxes.
6. `reconstruct_validate`, `reconstruct_verify`, then `project_integrity`.
7. `variation_build` once; `variation_validate` the package. Install only with explicit consent.

## Examples

```json
{"name": "sprite_list", "arguments": {"project_dir": "/work/project", "editable_only": true, "limit": 50}}
```

```json
{"name": "variation_build", "arguments": {"project_dir": "/work/project", "output_root": "/work/packages",
  "id": "variant", "name": "Variant"}}
```

## Cautions

- Review generated art before importing; scripts can anchor on the wrong poses or colours.
- Re-running an import is deterministic, but reverting uses `sprite_revert` per sprite (or `all=true`).
- Never commit extracted or edited PNGs of game art to the repository.

## Limitations

- Art cannot extend outside stored spans; non-right-facing or differently cropped poses may be skipped by the
  script, leaving those sprites unchanged.
- Batch import is sequential per tool call; if a later step fails, already-imported sprites remain saved and
  must be reverted or corrected.

## Error Handling

- If a PNG is rejected, inspect the error (size/span/palette) and fix the script output; do not force RGBA.
- If `reconstruct_verify` fails, use `sprite_list` (`only_modified=true`) to find edits and `sprite_compare` each.
- If package validation fails, do not distribute; fix and rebuild.

## Validation

- `variation_validate` valid; `reconstruct_verify` round-trip OK; `project_integrity` OK.
- Per-sprite `sprite_compare` results match the script's manifest of intended changes.
- Manual in-game check remains pending; log visual results with the checklist in
  [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md).

## References

- [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md)
- [SPRITE_RECONSTRUCTION.md](../../../docs/SPRITE_RECONSTRUCTION.md)
- [EDITOR_GUIDE.md](../../../docs/EDITOR_GUIDE.md)
- [bundle-and-game-transfer Skill](../bundle-and-game-transfer/SKILL.md)
