---
name: palette-reset-and-stock
description: Understand palette resolution order and reset a project back to its stock or embedded palette.
---

# Reset to stock palette

## Objective

Return a project to its original palette (stock `.pal` row 0, or the `.cg` embedded palette when no stock
file exists) and explain how the active palette is resolved.

## Prerequisites

- A project that currently has (or previously had) a custom palette, or any project to inspect.

## Knowledge

- Resolution order for previews/rendering: project `palette/palette.pal` (custom) → stock `chrNNN.pal`
  row 0 → embedded `.cg` palette (alpha forced opaque). Index 0 is always transparent.
- Reset deletes the project palette file/reference and updates `project.json` (`hasCustomPalette=false`);
  saved sprite edits are unaffected.
- Stock `.pal` files are read-only inputs and are never modified. Fact `format-pal`.

## MCP Tools

- `palette_project_info`, `palette_clear_project`, `palette_set_project`
- `sprite_render`, `sprite_compare`
- `project_integrity`

## Procedure

1. `palette_project_info` to record current mode (`custom` true/false, label, stock rows).
2. `palette_clear_project` with `project_dir` to remove the project custom palette.
3. `palette_project_info` again: expect stock/embedded mode (or stock row 0 if a stock `.pal` was supplied).
4. `sprite_render` a few sprites to confirm original colours; `sprite_compare` remains unchanged.
5. Run `project_integrity` to confirm originals still match.

## Examples

```json
{"name": "palette_clear_project", "arguments": {"project_dir": "/work/character"}}
```

CLI equivalent: `uni2-sprite palette reset --project /work/character --json`.

## Cautions

- Resetting removes the project's `palette/palette.pal`; keep a copy elsewhere if you might want it back.
- Resetting does not change pixels; saved edits remain. If the package relies on a custom palette, reset the
  project does not alter already built packages.
- Do not edit stock `.pal` files to "reset" a game installation.

## Limitations

- There is no per-project multiple-palette library or undo history yet; reset is a single fallback step.
- Stock rows 1+ cannot be chosen as the project preview palette through the current CLI/MCP (only custom
  `.pal` or stock row 0).
- In-game palette revert behavior (after deselecting a variation) is handled by UNI2-IM and is **not verified**
  inside the running game here.

## Error Handling

- Calling reset on a project with no custom palette succeeds as a no-op (idempotent); check `palette_project_info`.
- If `project_integrity` fails after any step, originals changed externally; stop and investigate.

## Validation

- `palette_project_info` reports custom false / stock or embedded mode after reset.
- `sprite_render` matches the original project export.
- `project_integrity` ok; CLI `palette info --json` agrees.

## References

- [PALETTE_INTEGRATION.md](../../../docs/PALETTE_INTEGRATION.md)
- [PROJECT_FORMAT.md](../../../docs/PROJECT_FORMAT.md)
- [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md)
