---
name: palette-import-export
description: Work with palette-bearing PNG previews today and understand the planned palette import/export commands.
---

# Palette import and export

## Objective

Explain what palette import/export is possible in the current release, how to move colours between PNGs and
custom `.pal` files manually/scripted, and what PAL Color Studio will add.

## Prerequisites

- A project with at least one sprite or an active palette.
- Optional: Python 3 with Pillow for PNG palette inspection.

## Knowledge

- Indexed PNGs exported by the tool embed the active palette colours in the PNG palette chunk; pixel bytes are
  indices. RGB preview PNGs and comparison PNGs are rendered images — they are not sources of index data.
- Current tools that read/write palette data: `format_inspect_palette` (read), `palette_write_custom` (write
  new custom `.pal` from a base + RGB overrides), `palette_set_project` / `palette_clear_project`.
- **Not implemented yet**: CLI palette conversion/list/inspect/create/import/export/compare/validate/preview,
  PNG-palette → `.pal` conversion, palette library and interactive colour editor. Those are planned in
  [PALETTE_STUDIO.md](../../../docs/PALETTE_STUDIO.md).

## MCP Tools

- `format_inspect_palette`, `palette_write_custom`
- `palette_project_info`, `palette_set_project`, `palette_clear_project`
- `sprite_export_png` (indexed=true keeps indices and active colours), `sprite_render`
- `script_lua_run` (read-only palette summary inside sandbox)

## Procedure

1. To inspect a `.pal`: `format_inspect_palette`; copy metadata/colours from the returned sample or parse the
   file format described in [PALETTE_INTEGRATION.md](../../../docs/PALETTE_INTEGRATION.md).
2. To build a custom palette from a stock/custom base: compute desired RGB values offline (for example from a
   palette strip PNG you designed), then call `palette_write_custom` with per-index overrides for 1–255.
3. To preview: `palette_set_project` then `sprite_render` or `sprite_export_png` (`indexed=true` to keep the
   index mapping; `indexed=false` renders the visible colours).
4. To export colours for sharing: read the 1024-byte colour row from a custom `.pal` (bytes 16..1039 of the
   1176-byte container) and save as a PNG swatch externally; there is no built-in palette-strip exporter yet.
5. To revert, `palette_clear_project`.

## Examples

```json
{"name": "sprite_export_png", "arguments": {"project_dir": "/work/character", "sprite_id": 8,
  "output_path": "/work/sprite8.png", "indexed": true}}
```

```json
{"name": "palette_write_custom", "arguments": {"base_pal_path": "/work/chr007.pal",
  "output_path": "/work/out/theme.pal", "name": "Theme", "creator": "MrWest",
  "description": "Preview palette", "colors": [{"index": 1, "r": 12, "g": 34, "b": 56}]}}
```

## Cautions

- Do not treat an RGBA preview PNG as an index source unless you intentionally use the exact-colour RGBA
  import path; exact palette import is the safe default.
- Converting a PNG palette to `.pal` externally must stay 256 entries × 1024 bytes RGBA (or match the chosen
  custom container format) — an invalid file is rejected by `palette_set_project`.
- Do not modify PNG palette colours to edit game colours; update the project palette instead.

## Limitations

- No CLI/MCP command imports or exports a palette from/to an image file yet.
- No palette-only variation package builder; `variation_build` requires saved sprite edits.
- Unknown custom `.pal` sections are not preserved byte-exactly on rewrite.
- In-game rendering of an applied palette variation is not verified in this environment.

## Error Handling

- `palette_write_custom` schema errors: check `colors` items (index 1–255, integer r/g/b 0–255) and required
  metadata types.
- `palette_set_project` rejects invalid `.pal`: inspect with `format_inspect_palette` and rebuild.
- `sprite_export_png` failure on unwritable path: choose a scratch output path.

## Validation

- `format_inspect_palette` confirms the generated palette; `palette_project_info` shows expected colours.
- Indexed PNG round-trip: export, re-import unchanged, `sprite_compare` reports 0 changed pixels.
- `variation_validate` valid when the palette is packaged.

## References

- [PALETTE_INTEGRATION.md](../../../docs/PALETTE_INTEGRATION.md)
- [PALETTE_STUDIO.md](../../../docs/PALETTE_STUDIO.md)
- [PROJECT_FORMAT.md](../../../docs/PROJECT_FORMAT.md)
