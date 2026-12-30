---
name: palette-file-format
description: Recognize stock .pal rows, UNI2-IM custom palette containers and the project palette format.
---

# Palette file format

## Objective

Identify which `.pal` family a file belongs to and know what this project can read, write and validate today.

## Prerequisites

- A `.pal` file copied from your own game/UNI2-IM installation to a scratch folder.
- `uni2-mcp` or `uni2-sprite`.

## Knowledge

- Stock `chrNNN.pal`: 16-byte header with row count at offset 12, then count × 1024-byte rows (BGRA byte order);
  stock character files audited here have 130 rows / 133136 bytes. Row 0 is the default preview palette.
- UNI2-IM custom `.pal`: raw 1024-byte row; legacy `UIPL` (magic, version, name/creator/description, 1024
  colour bytes); or a counted container whose palette starts at offset 4 or 16, optionally with effect colours
  (second 1024-byte row when count ≥ 2, or a `UI2E` compact block) and an optional `UN2E`-style
  `UNI2IMPL` metadata trailer (8-byte magic `UNI2IMPL` + 32-byte name + 32-byte creator + 64-byte description).
- `pal::serializeFile` writes the 1176-byte container: 16-byte header `{0x0000ffff,1,0,1}`, one 1024-byte row,
  and a 136-byte `UNI2IMPL` trailer (no effect block). Fact `format-pal`.
- Index 0 is always transparent when rendering sprites; palette alpha is metadata, not sprite transparency.
- Byte-exact preservation of unknown data when rewriting existing custom `.pal` containers is **not yet
  implemented**; it is planned for PAL Color Studio ([PALETTE_STUDIO.md](../../../docs/PALETTE_STUDIO.md)).

## MCP Tools

- `format_inspect_palette` — identify and summarize a `.pal` file
- `palette_project_info` — describe the active project palette
- `knowledge_get_format` — read the `pal` format fact
- `palette_write_custom` — create a UNI2-IM custom palette (writes a new 1176-byte container)

## Procedure

1. Call `format_inspect_palette` with `path` to your `.pal`; read the detected family, row count, metadata and
   colour sample.
2. For a project, call `palette_project_info` to see whether it uses a custom `.pal` or stock/embedded palette.
3. Use row 0 for previews and packaging; other stock rows are preserved only by the stock file itself.
4. When creating a new custom palette, prefer `palette_write_custom` with explicit RGB overrides for indices
   1–255 (index 0 stays transparent).

## Examples

```json
{"name": "format_inspect_palette", "arguments": {"path": "/work/chr007.pal"}}
```

```json
{"name": "palette_write_custom", "arguments": {"base_pal_path": "/work/chr007.pal",
  "output_path": "/work/out/custom.pal", "name": "My Palette", "creator": "MrWest",
  "colors": [{"index": 1, "r": 255, "g": 0, "b": 0}]}}
```

## Cautions

- Never write into the game's `data/` folder or edit stock `.pal` files in place.
- `palette_write_custom` replaces the output file only with `overwrite=true` (or `confirm_overwrite=true` when
  requested by the schema); ask before overwriting.
- Do not use palette alpha to make sprites transparent; index 0 controls transparency.

## Limitations

- In-game palette rendering has **not been verified** in this environment (status *Under investigation*).

- Existing custom `.pal` files with unknown sections or effect blocks are not rewritten byte-for-byte in this
  version; only new custom containers are serialized deterministically.
- Stock rows beyond row 0 are read-only previews; selecting arbitrary rows in-game is a UNI2-IM feature.
- There is no palette editor UI yet; the desktop editor only chooses/resets a project `.pal`.

## Error Handling

- Unrecognized `.pal` returns an inspection error; report the file and do not guess its format.
- `palette_project_info` on a project without custom palette reports stock/embedded mode — not an error.
- Invalid colour lists (index out of 1–255, missing fields) are rejected by the input schema.

## Validation

- `format_inspect_palette` on the written custom file reports the expected container and metadata.
- `palette_project_info` lists the expected colour count and sample after `palette_set_project`.
- `uni2-sprite palette info --json` gives the same view from the CLI.

## References

- [PALETTE_INTEGRATION.md](../../../docs/PALETTE_INTEGRATION.md)
- [PALETTE_STUDIO.md](../../../docs/PALETTE_STUDIO.md)
- [FORMAT_SUPPORT.md](../../../docs/FORMAT_SUPPORT.md)
- [src/formats/src/PalFile.cpp](../../../src/formats/src/PalFile.cpp)
