---
name: palette-troubleshooting
description: Diagnose common palette problems: wrong colours, rejected .pal files, package validation and transparency.
---

# Palette troubleshooting

## Objective

Diagnose and resolve palette-related failures without corrupting projects or packages.

## Prerequisites

- The failing project/path and the error message returned by CLI or MCP.
- `uni2-mcp` or `uni2-sprite` for inspection.

## Knowledge

- Active palette resolution: project custom → stock row 0 → embedded `.cg` palette. A missing custom palette
  falls back silently; an invalid custom file is rejected when applied.
- Index 0 is always transparent regardless of its RGB/alpha. Colours look wrong when a custom palette was
  applied (or not applied) versus what the variation/package expects.
- Package validation recomputes SHA-256 for `palette.pal` and the `.cg`; a mismatch means the file changed after
  build.
- Stock `.pal` files have 130 rows / 133136 bytes; custom files are 1024-byte raw rows or containers
  (1176 bytes for the serializer output, `UIPL`/`UI2E`/`UNI2IMPL` variants for existing files).

## MCP Tools

- `format_inspect_palette`, `palette_project_info`
- `sprite_render`, `sprite_compare`
- `variation_validate`
- `knowledge_get_format`, `knowledge_get_limitations`
- `audit_tail`

## Procedure

1. Read the exact error; identify whether the step was inspect, apply, render or validate.
2. `format_inspect_palette` the `.pal`; confirm family, row count and file size category.
3. `palette_project_info`: confirm whether the project is `custom` or stock/embedded; look at `label` and
   `stock_rows`.
4. If sprites look wrong: compare `sprite_render` before/after palette apply (or reset to stock and re-render).
5. If import fails with colour errors: the PNG is not indexed (or uses changed colours); re-export from the
   project as indexed PNG and retry.
6. If package validation fails: rebuild the package; do not hand-edit hashes.
7. If a write path is suspicious, `audit_tail` recent entries to see what the server did.

## Examples

```json
{"name": "palette_project_info", "arguments": {"project_dir": "/work/character", "max_colors": 8}}
```

```json
{"name": "format_inspect_palette", "arguments": {"path": "/work/packages/Character/Variant/palette.pal"}}
```

## Cautions

- Do not fix palette issues by editing `.cg` pixel data or stock `.pal` files.
- Do not disable checks or overwrite packages without understanding why validation failed.
- When in doubt, reset the project palette (`palette_clear_project`) to isolate palette vs pixel problems.

## Limitations

- In-game palette behaviour has **not been verified** in this environment (status *Under investigation*).

- If the problem is in-game only (variation not listed, colours wrong after selection), this environment cannot
  reproduce it; record the case with the manual checklist and inspect UNI2-IM logs on Windows.
- Palette alpha is not sprite transparency; issues involving alpha need sprite/index fixes, not palette
  changes.
- Some UNI2-IM custom `.pal` effect blocks are parsed but not reproduced byte-for-byte by the project writer.

## Error Handling

- Invalid `.pal`: rejected on apply; rebuild from a valid base with `palette_write_custom`.
- Missing exercise: if `palette_project_info` says stock/embedded, there is nothing to clear; that's expected.
- If `format_inspect_palette` cannot identify a file, report the format family as unknown and preserve the file
  unchanged.

## Validation

- `palette_project_info` and `sprite_render` agree with the intended palette.
- `variation_validate` valid after rebuild.
- `project_integrity` ok; `reconstruct_verify` ok.

## References

- [PALETTE_INTEGRATION.md](../../../docs/PALETTE_INTEGRATION.md)
- [PALETTE_STUDIO.md](../../../docs/PALETTE_STUDIO.md)
- [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md)
- [SECURITY.md](../../../docs/SECURITY.md)
