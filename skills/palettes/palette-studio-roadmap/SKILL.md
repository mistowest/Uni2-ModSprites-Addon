---
name: palette-studio-roadmap
description: Know exactly what PAL Color Studio plans and which palette features are not available yet.
---

# PAL Color Studio roadmap

## Objective

Prevent agents and users from assuming palette features that are specified but **not implemented**. Use only
the existing project-palette primitives and describe the rest as planned.

## Prerequisites

- None; the most recent status is in [PALETTE_STUDIO.md](../../../docs/PALETTE_STUDIO.md) and
  [ROADMAP.md](../../../docs/ROADMAP.md).

## Knowledge

- **Implemented and tested today**: `PalFile` parsing (stock `.pal`, raw custom, `UIPL`, counted containers,
  `UI2E` effect block parsing, `UNI2IMPL` trailer), writing a deterministic 1176-byte custom container;
  CLI `palette set|reset|info`; MCP `format_inspect_palette`, `palette_project_info`, `palette_set_project`,
  `palette_clear_project`, `palette_write_custom`; editor Palette menu choose/reset; optional `palette.pal` in
  Type B packages. For every valid package under `Packs/ModSprites/<Character>/<Variation>/` the native UNI2-IM
  add-on generates a selectable 1176-byte `Palettes/<Character>/<Variation>.pal` (from `palette.pal`, or the
  `.cg` embedded palette with index 0 normalized) without overwriting unrelated `.pal` files, and bridges the
  local in-game palette choice to the matching `.cg` override. Automated tests cover palette generation,
  adoption/collision handling, legacy state migration and status serialization; in-game pickup is pending.
- **Planned (not implemented)**: PAL Color Studio UI area with palette library, 256-colour editor, swatches,
  live preview, variations, history/undo; byte-exact preservation of unknown `.pal` data; CLI palette
  list/inspect/create/import/export/compare/validate/preview/build; ~15 expanded palette MCP tools;
  palette-only variation packages; palette↔character mapping analysis; dedicated palette round-trip tests
  beyond existing inspector coverage. Status in the project roadmap is *Not started* for the studio itself
  and *Partially implemented* for palette primitives where applicable.
- In-game validation of palette variations is **not verified** in this environment.

## MCP Tools

- `format_inspect_palette`, `palette_project_info`
- `palette_set_project`, `palette_clear_project`, `palette_write_custom`
- `knowledge_get_format`, `knowledge_get_limitations`
- `variation_validate`

## Procedure

1. Before promising a palette feature, check [PALETTE_STUDIO.md](../../../docs/PALETTE_STUDIO.md) and
   [ROADMAP.md](../../../docs/ROADMAP.md).
2. If the user asks for a palette library/editor/history/round-trip preserve mode, explain it is planned and
   offer the current workaround (inspect `.pal`, generate new custom `.pal` via `palette_write_custom`, apply
   to project, package with `variation_build`).
3. Never invent CLI flags or MCP tool names for palette features that do not exist; use only the tools listed.
4. When implementing palette features later, update the generator/docs, schemas, tests, this Skill and the
   roadmap together.

## Examples

Current palette-only command set:

```bash
uni2-sprite palette info  --project /work/character --json
uni2-sprite palette set   --project /work/character --pal /work/custom.pal --json
uni2-sprite palette reset --project /work/character --json
```

## Cautions

- Do not claim PAL Color Studio is available in the editor; the editor only has project palette choose/reset.
- Do not describe the 8 palette Skills as proving palette-editor implementation; they document primitives and
  the plan.
- Do not fabricate palette round-trip preservation: unknown custom container bytes are not preserved today.

## Limitations

- The editor still has a single workspace (no Sprinter Editor / PAL Color Studio / Character Browser /
  Projects / Tools sections yet).
- Palette import/export from images, colour editing, history and palette-only packages are absent.
- No palette corpus analysis exists; character palette facts are limited to stock row count (130) and the
  active palette pipeline.

## Error Handling

- If asked to perform an unimplemented palette operation, refuse clearly and point to the roadmap and the
  supported workaround; do not simulate results.
- If a generated palette fails inspection, treat it as a bug in the provided colours/base, not as a missing
  feature.

## Validation

- Compare any palette claim against the tool list in [MCP_TOOLS_REFERENCE.md](../../../docs/MCP_TOOLS_REFERENCE.md)
  and CLI `uni2-sprite --help`.
- Confirm this Skill stays consistent with [PALETTE_STUDIO.md](../../../docs/PALETTE_STUDIO.md); both must
  state that the studio is planned.

## References

- [PALETTE_STUDIO.md](../../../docs/PALETTE_STUDIO.md)
- [ROADMAP.md](../../../docs/ROADMAP.md)
- [PALETTE_INTEGRATION.md](../../../docs/PALETTE_INTEGRATION.md)
- [CHANGELOG.md](../../../docs/CHANGELOG.md)
