---
name: palette-safety
description: Apply palette-specific safety rules to avoid corrupting sprites, packages or game installations.
---

# Palette safety

## Objective

Keep palette operations non-destructive: protect stock `.pal` files, preserve index semantics and avoid
unsupported rewrites.

## Prerequisites

- General safety knowledge ([safety-and-validation](../../general/safety-and-validation/SKILL.md)).
- Any palette file you intend to inspect, apply or create.

## Knowledge

- Sprite pixels are palette **indices**. Changing a palette never changes indices; importing an indexed PNG
  compares indices, not colours.
- Index 0 is transparent regardless of palette colour/alpha. Do not use alpha to hide pixels.
- Stock `.pal` files (130 rows, 133136 bytes in audited characters) are read-only reference data; project and
  package palettes are copies/writes in project or output folders.
- `palette_set_project` writes only inside the project (`palette/palette.pal`); `palette_write_custom` writes
  to an explicit output path and respects overwrite flags.
- Existing custom `.pal` containers are parsed for inspection; unknown sections/effects are not preserved
  byte-for-byte on rewrite in the current version.

## MCP Tools

- `format_inspect_palette` — inspect before use
- `palette_write_custom`, `palette_set_project`, `palette_clear_project`
- `palette_project_info`
- `variation_validate` — confirms palette hash in a package
- `audit_tail` — review recorded write calls

## Procedure

1. Copy any game `.pal` you want to experiment with into a scratch folder; never point outputs at the game
   installation's `data/` folder.
2. Inspect the base palette with `format_inspect_palette`; confirm it is stock or the expected custom family.
3. Create new custom palettes to a fresh output path; avoid overwriting until the user authorizes it.
4. Apply to a project with `palette_set_project`; remember this changes preview/export colours only.
5. Validate packages with `variation_validate` after including `palette.pal`.
6. Review `audit_tail` if a write path looks unexpected.

## Examples

```json
{"name": "format_inspect_palette", "arguments": {"path": "/work/chr007.pal", "max_colors": 16}}
```

## Cautions

- Never write custom files over stock `.pal` copies used as inputs elsewhere.
- Do not include a palette-only change expecting `variation_build` to package it; it needs saved sprite edits.
- Palette metadata fields (`name`, `creator`, `description`) are stored in the 136-byte trailer; keep them
  truthful and avoid control characters.

## Limitations

- Preserving unknown bytes when editing an existing custom `.pal` is not implemented yet.
- No palette diff/compare validation beyond inspection exists; verify colour overrides manually or with a
  small script reading the 1176-byte container.
- In-game selection/reversion of palette variations is not verified inside the running game.

## Error Handling

- Rejected palette (wrong size/format): stop and inspect; do not truncate or pad files by hand.
- Overwrite refusal: choose a new path or ask for authorization.
- Hash mismatch during package validation: rebuild the package from the project.

## Validation

- `format_inspect_palette` on output shows expected family, metadata and colours.
- `palette_project_info` shows the applied custom palette; `project_integrity` stays ok.
- `variation_validate` is valid for packages containing the palette.

## References

- [SECURITY.md](../../../docs/SECURITY.md)
- [PALETTE_INTEGRATION.md](../../../docs/PALETTE_INTEGRATION.md)
- [PALETTE_STUDIO.md](../../../docs/PALETTE_STUDIO.md)
