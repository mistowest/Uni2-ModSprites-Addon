---
name: sprite-editing-basics
description: Understand UNI2 .cg sprites, palette indices, writable spans and safe pixel editing through MCP.
---

# Sprite editing basics

## Objective

Explain what is safe and legal to edit in a `.cg` archive and guide a first correct index-preserving edit.

## Prerequisites

- A Uni2 sprite project created from your own game files (`chrNNN.cg`, plus optional `.pal/.pat/.ha6`).
- An MCP client connected to `uni2-mcp` (see [MCP_INSTALLATION.md](../../../docs/MCP_INSTALLATION.md)).
- A working PNG viewer/editor that preserves 8-bit indexed PNGs (for external editing).

## Knowledge

- `.cg` is a BMP Cutter3 archive: header + eight embedded 1024-byte palettes at `0x14`, image table at
  `0x2014`, iterated alignment rectangles ("spans") holding 8bpp pixel indices. Fact `format-cg`.
- Only images with `typeId == 0`, 8bpp, inline spans, `copyFlag == 0` and no overlapping / out-of-bounds
  spans are editable. Stock characters pass this for all images. Facts `limitation-unsupported-encodings`,
  `limitation-sparse-spans`.
- Palette index 0 is transparent; palette alpha bytes are not sprite transparency. Palette index 1–255
  selects colours from the active palette.
- **Real pixel edits:** palette-index bytes are written into the `.cg` spans.
- `.ha6` and `.pat` are read-only and never modified. Facts `limitation-readonly-ha6-pat`.

## MCP Tools

- `knowledge_get_format` — read format facts (`cg`, `pal`)
- `format_inspect_cg`, `format_inspect_cg_image` — inspect headers, spans and pixel histograms
- `sprite_list`, `sprite_info`, `sprite_render` — locate and view sprites
- `sprite_export_png`, `sprite_import_png`, `sprite_edit_pixels`, `sprite_revert` — edit operations

## Procedure

1. Call `knowledge_get_format` for `cg` and `pal` to confirm the format rules.
2. Use `sprite_list` with `editable_only=true`; pick a sprite and call `sprite_info` to read dimensions, bounds,
   `editable` and writable spans.
3. Render it with `sprite_render` (palette preview, checker background, zoom 1–8).
4. Export an 8-bit indexed PNG with `sprite_export_png` (`indexed=true`).
5. Paint only with indices 0–255 inside writable spans; index 0 erases to transparent.
6. Import with `sprite_import_png`; non-zero pixels outside spans, dimension changes and RGBA input are
   rejected by default.
7. Review with `sprite_compare` (changed pixel count and bounding box), then save edits by validating.

## Examples

```json
{"name": "sprite_list", "arguments": {"project_dir": "/work/character", "editable_only": true, "limit": 5}}
```

```json
{"name": "sprite_export_png", "arguments": {"project_dir": "/work/character", "sprite_id": 8,
  "output_path": "/work/sprite8.png", "indexed": true}}
```

## Cautions

- Do not convert working PNGs to RGBA unless you intentionally use `accept_rgba` (exact colour mapping only).
- Never modify `original/` files; the project checks their hashes on every validation.
- Edits outside stored spans cannot be stored; the import rejects them instead of silently cropping.

## Limitations

- Only 8bpp typeId 0 inline-span images are editable; `.cg` files with other encodings are read-only.
- Palette transparency is index 0 only. Alpha in `.pal` rows is ignored for rendering.
- In-game rendering of your edit is **not verified** here (status *Under investigation*); follow the
  manual checklist in [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md).

## Error Handling

- `sprite_import_png` returns an error for size mismatch, out-of-span pixels, invalid index or bad PNG;
  nothing is saved. Fix the PNG and retry.
- `project_integrity` failures mean originals changed; recreate the project from fresh copies.
- Unknown sprite IDs return an error listing valid IDs; re-run `sprite_list`.

## Validation

- `sprite_compare` shows the intended changed pixels.
- `project_integrity` returns valid; `reconstruct_verify` returns a byte-stable round-trip; `reconstruct_validate`
  succeeds before packaging.

## References

- [FORMAT_SUPPORT.md](../../../docs/FORMAT_SUPPORT.md)
- [SPRITE_RECONSTRUCTION.md](../../../docs/SPRITE_RECONSTRUCTION.md)
- [EDITOR_GUIDE.md](../../../docs/EDITOR_GUIDE.md)
- [knowledge/index.json](../../../knowledge/index.json)
