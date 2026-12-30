---
name: custom-palette-project
description: Create or apply a UNI2-IM custom palette to a sprite project and preview sprites with it.
---

# Custom palette in a project

## Objective

Change the active preview/export palette of a project by applying a UNI2-IM custom `.pal` (or creating a new
one from a base palette) without altering sprite pixel indices.

## Prerequisites

- A project created from your own files.
- A base `.pal` (stock row 0 or existing custom) and an output path outside the game folder.

## Knowledge

- Sprite pixels store palette indices; a project palette changes displayed/exported colours, not pixel bytes.
- Applying a palette writes `palette/palette.pal` inside the project and updates `project.json`
  (`hasCustomPalette`, palette metadata). Reset removes it and falls back to stock `.pal` row 0, then to the
  embedded `.cg` palette (alpha forced opaque).
- The desktop editor exposes only **Choose .pal** and **Reset to stock** under the Palette menu. Fact
  `workflow-lua` is unrelated to palettes; see [PALETTE_INTEGRATION.md](../../../docs/PALETTE_INTEGRATION.md).

## MCP Tools

- `palette_project_info`, `palette_set_project`, `palette_clear_project`, `palette_write_custom`
- `sprite_render`, `sprite_compare`, `sprite_export_png`
- `format_inspect_palette`

## Procedure

1. Inspect the project palette with `palette_project_info`.
2. Optionally create a custom palette from a base with `palette_write_custom`: provide `base_pal_path`,
   `output_path`, metadata (`name`, `creator`, `description`) and `colors` overrides
   (`[{"index": 1, "r": R, "g": G, "b": B}, ...]`; index 0 stays transparent).
3. Apply it with `palette_set_project` (`project_dir`, `pal_path`). Re-render previews with `sprite_render`.
4. Export working PNGs (`sprite_export_png`, `indexed=true`) uses the active palette's colours in its PNG
   palette; pixel indices remain unchanged.
5. To package an alternate palette with a variation, pass `palette_override` to `variation_build`.
6. To return to stock, `palette_clear_project` and re-render to confirm.

## Examples

```json
{"name": "palette_set_project", "arguments": {"project_dir": "/work/character",
  "pal_path": "/work/out/custom.pal"}}
```

```json
{"name": "palette_clear_project", "arguments": {"project_dir": "/work/character"}}
```

## Cautions

- Applying a palette does not change saved edits; existing saved PNGs keep their indices but their preview
  colours change. Re-export before external editing if colour choice matters.
- Do not pass a `.pal` inside the game's `data/` folder as `pal_path` if the tool would write there; it only
  writes inside the project.
- `palette_write_custom` overwrites its output only when allowed; check metadata fields.

## Limitations

- In-game palette rendering has **not been verified** in this environment (status *Under investigation*).

- No palette editing UI, colour picker, palette library, live preview panel or undo/redo history exists yet;
  those belong to the planned PAL Color Studio ([PALETTE_STUDIO.md](../../../docs/PALETTE_STUDIO.md)).
- Rewriting existing custom `.pal` containers does not preserve unknown data byte-for-byte yet.
- Palette-only variations (shipping `palette.pal` without a rebuilt `.cg`) are not built by the current
  `variation_build`; it always packages saved sprite edits.

## Error Handling

- Invalid `.pal`: `palette_set_project` fails and leaves the previous palette; run `format_inspect_palette` first.
- Missing project palette: `palette_project_info` reports stock/embedded mode; no error.
- `palette_write_custom` schema errors (bad index or colour type) reject the call before writing.

## Validation

- `palette_project_info` shows `custom: true`, expected name/creator and sample colours.
- `sprite_render` shows the new colours; `sprite_compare` still shows the same changed pixel count.
- After `palette_clear_project`, `palette_project_info` reports stock/embedded mode.
- `project_integrity` remains ok.

## References

- [PALETTE_INTEGRATION.md](../../../docs/PALETTE_INTEGRATION.md)
- [PALETTE_STUDIO.md](../../../docs/PALETTE_STUDIO.md)
- [EDITOR_GUIDE.md](../../../docs/EDITOR_GUIDE.md)
