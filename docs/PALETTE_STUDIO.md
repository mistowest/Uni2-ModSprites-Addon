# PAL Color Studio

> **Status: planned (not implemented) beyond the existing project-palette primitives.** This document specifies
> the intended module and records exactly what exists today so status remains honest.

## What exists today (validated primitives)

- `PalFile` parser/writer (`src/formats/src/PalFile.cpp`): stock `.pal` (16-byte header + 130 rows × 1024 bytes,
  BGRA order) and UNI2-IM custom palette containers (raw 1024 bytes, legacy `UIPL`, counted container with
  optional `UI2E` effect block/trailer), plus serialization of a custom single-palette container (16-byte counted
  header + 1024-byte RGBA row + 136-byte `UNI2IMPL` trailer with name/creator/description).
- Project palette workflow: `uni2-sprite palette set|reset|info`; MCP `palette_project_info`,
  `palette_set_project`, `palette_clear_project`, `palette_write_custom`; editor menu **Choose .pal** / **Reset**.
- Palette resolution order: project custom `palette/palette.pal` → stock `.pal` row 0 → `.cg` embedded palette
  (alpha forced opaque). Index 0 is always transparent (palette alpha is never sprite transparency).
- Optional `palette.pal` inside Type B variation packages for project/palette workflows and the UNI2-IM add-on
  (native DLL + `menu.lua` status/diagnostics window). For each valid package under
  `Packs/ModSprites/<Character>/<Variation>/`, the add-on generates one selectable 1176-byte counted UNI2-IM
  palette at `Palettes/<Character>/<Variation>.pal` from `palette.pal` (preferred) or the `.cg` embedded palette
  (index 0 normalized to stock, alpha forced opaque); unrelated or modified `.pal` collisions block that package
  and are preserved. Selecting the generated palette in the normal in-game palette menu activates the matching
  variation for that side; in battle the add-on swaps the package `chrNNN.cg` in memory through a shadow palette
  owner (no `.cg` is written to `Mods/`), while stock/foreign/empty selections keep the original archive and
  selection/lobby previews stay original. Generated palettes are suppressed from online palette/lobby sharing.
  The status window also offers a **Diagnostics** export per valid variation (see
  [DIAGNOSTICS_EXPORT.md](DIAGNOSTICS_EXPORT.md)).

## Known gaps (not yet implemented)

1. **Byte-exact unknown-data round-trip**: rewriting custom `.pal` containers currently regenerates the
   container from parsed fields; unknown sections/trailing data inside existing custom files are not preserved
   byte-for-byte. The plan is to retain raw chunks and rewrite only the 1024-byte palette row.
2. **No palette library, colour editor, live preview, grouped swatches, variations or undo/redo history** in the
   desktop UI. The editor has only the project palette panel and `.pal` chooser/reset.
3. **No full palette CLI**: only `palette set|reset|info` exist (no `list|inspect|create|import|export|compare|
   validate|preview|build`).
4. **No expanded MCP palette domain**: only the 4 project-palette tools exist (the planned set is ~15 tools).
5. **Palette skills** exist as 8 seed Skills under `skills/palettes/`; they describe the current primitives and
   the planned studio APIs explicitly.
6. **No palette ↔ character mapping analysis** (requires real `.pal` corpus research; results must be marked
   indeterminate when not proven).

## Planned architecture

### UI area

Top-level editor sections: **Sprinter Editor** (current sprite workspace), **PAL Color Studio**, **Character
Browser**, **Projects**, **Tools**. PAL Color Studio is planned to contain:

- Palette library (stock `.pal`, custom `.pal`, project palettes, `.cg` embedded palettes) with metadata.
- 256-slot indexed colour table editor with hex/RGB(A) fields, keyboard navigation, multi-select groups.
- PNG export/import previews (palette strips), colour search and duplicate detection.
- Live preview over the current sprite with original-palette toggle and checker transparency.
- Variations (save as new `.pal`, compare, rename metadata), history/undo-redo and explicit validation.
- Round-trip preserve mode for unknown `.pal` data.

### Core

- `PaletteDocument` that keeps the original file bytes plus parsed structure; `write()` patches only the known
  palette payload and preserves unknown chunks/trailers byte-for-byte.
- Validators for stock rows, custom palette containers, effect-block references and declared sizes.
- Palette analysis helpers with explicit `indeterminate` results when mapping cannot be proven.

### CLI (planned)

`uni2-sprite palette list|inspect|create|import|export|compare|validate|preview|build` plus project commands,
all with `--json` and safe output rules.

### MCP (planned)

Expanded `palettes` domain (~15 tools): inspect/list/create/set/rename colour slots, import/export, compare,
validate, preview render, build palette-only variation package (`palette.pal` without `.cg`), install/reset,
backup/restore, all with input/output schemas and audit logging.

### Safety

- Never modify stock `.pal` files in the game folder.
- Preserve unknown data when editing existing custom `.pal` containers (once round-trip preservation lands).
- Palette alpha is metadata; transparency stays index 0.
- Palette-only variations must never alter `.cg`, `.ha6`, `.pat` or gameplay files.

## References

- [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md) — formats and UNI2-IM Palettes integration
- [FORMAT_SUPPORT.md](FORMAT_SUPPORT.md) — current `.pal` read/write support
- [ROADMAP.md](ROADMAP.md) — status table
- `src/formats/include/sprite/PalFile.h`, `src/formats/src/PalFile.cpp`
- `skills/palettes/`
