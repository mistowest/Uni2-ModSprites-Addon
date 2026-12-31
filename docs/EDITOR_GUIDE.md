# Editor Guide

Uni2-ModSprites-Addon has two desktop frontends sharing `EditorModel`:

- **GTK 3** on Linux (`uni2-sprite-editor`)
- **Win32/GDI** on Windows (`uni2-sprite-editor.exe`)

Both edit real indexed pixels inside a project. Features not present in one frontend are listed at the end.

## Language and default English

The whole repository is written in **English by default**; Portuguese (`pt-BR`) and Spanish (`es`) documentation
is available under `docs/pt-BR/` and `docs/es/` and from the README language links.

The desktop UI is English by default. You can switch UI labels to Portuguese or Spanish with the environment
variable `UNI2_UI_LANG` (values `en`, `pt-BR` / `pt`, `es`). If unset, `LC_ALL`/`LANG` starting with `pt` or `es`
is used, otherwise English.

```bash
UNI2_UI_LANG=pt-BR ./build/uni2-sprite-editor
UNI2_UI_LANG=es ./build/uni2-sprite-editor
```

CLI, MCP schemas and JSON field names are always English (machine contract). Localized user documentation is
in [pt-BR/](pt-BR/README.md) and [es/](es/README.md) when viewing the full docs set.

## Dark mode (GTK 3)

The GTK 3 editor uses the bundled Adwaita theme and supports a light and a dark variant:

- **View → Dark mode** switches the whole UI between light and dark at runtime.
- The Linux AppImage defaults to **dark** unless the desktop explicitly reports a `prefer-light` color-scheme
  preference (the linuxdeploy GTK hook normally falls back to light when no preference is reported).
- Set `UNI2_UI_THEME=dark` or `UNI2_UI_THEME=light` to force the initial theme (it overrides the desktop
  preference and works for source builds and the AppImage alike). Without it, a source build keeps the host GTK
  theme and the menu item reflects its brightness; enabling the option switches to Adwaita.
- The Win32 frontend uses native controls and has no light/dark theme switch.

```bash
UNI2_UI_THEME=light ./Uni2-ModSprites-Addon-0.1.0-x86_64.AppImage
UNI2_UI_THEME=dark ./build/uni2-sprite-editor
```

The *Background* combo in the toolbar is separate: it only changes the sprite canvas backdrop for inspection.

## Quick start

1. **New project** (`Ctrl+N` on Win32 / toolbar *New*): choose a project folder, project name, the required
   `chrNNN.cg`, and optionally `chrNNN.pal` (stock), `chrNNN.pat`, `chrNNN.ha6` and a custom `.pal`. Leave
   *Extract all sprites immediately* checked (default).
2. The sprite list fills with ID, dimensions, format, palette flag, frames, animations and modified status.
   Thumbnails are 8-bit indexed previews rendered with the active palette.
3. Select a sprite. The canvas renders the working sprite with the selected background (checker by default).
4. Paint with the left mouse button (press and drag to draw a line), pick an index with the right mouse button,
   or click a swatch in the active palette panel.
5. **Save sprite** (`Ctrl+S` on Win32) writes the edited indexed PNG to `edits/sprites/NNNN.png` and updates
   `edits/edits.json`. Saving validates the bitmap against the original `.cg` spans first; unrepresentable edits
   are rejected and never recorded.
6. **Validate** checks project integrity, reconstructs the `.cg` in memory, re-parses it and verifies unedited
   data and round-trip.
7. **Build package** writes a Type B variation package (manifest format 2: `manifest.json`, rebuilt `.cg`,
   optional `palette.pal`) for UNI2-IM.
8. **Install package** (confirm dialog) copies a validated package to
   `<UNI2-IM>/Packs/ModSprites/<CharacterFolder>/<VariationName>/`; it never writes to the game's `data/` folder
   (the add-on generates the selectable `Palettes/<CharacterFolder>/<VariationName>.pal`).

## Canvas controls

| Action | Effect |
|---|---|
| Left click / drag | paint the current palette index (index 0 = transparent) |
| Right click | sample the palette index under the cursor |
| Zoom + / − / 1x | nearest-neighbour scale of the canvas |
| Background | checker, transparent, dark, light (view-only) |
| Compare | side-by-side original vs working sprite |
| Filter | substring filter over sprite IDs/names; *Only modified* |
| Undo / Redo | in-memory pixel history (not saved until *Save sprite*) |
| Revert | removes the saved edit for the selected sprite |
| Import PNG | import an 8-bit indexed PNG (dimensions and spans are checked) |
| External editor | export the working indexed PNG, open it in the OS editor, then *Import external* |
| Palette | choose a custom `.pal` for the project or reset to stock row 0 / embedded palette |

Pixel index 0 is always transparent. Painting uses palette indices, never RGB, so palette swaps by the game keep
working. Pixels outside the stored alignment spans are implicitly transparent and cannot be painted: the paint
call is ignored and the import error explains the exact coordinate.

## Working with the palette panel

- The active palette resolves in order: project custom `palette/palette.pal` → row 0 of the stock `.pal` →
  `.cg` embedded palette (alpha forced opaque).
- Clicking a swatch selects the brush index shown in the palette panel.
- *Choose .pal* loads a UNI2-IM custom `.pal` (raw 1024 bytes, legacy `UIPL`, counted container with optional
  `UI2E` effect block/trailer) or a stock `.pal` row 0; *Reset* restores the stock/embedded palette.
- Changing the palette affects previews and indexed PNG palette tables written on save; it does not rewrite
  sprite pixels. To colour sprites in-game, include `palette.pal` in the variation package or ship a `.pal`
  separately (see [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md)).

Note: the current palette controls are project-palette primitives. The richer PAL Color Studio (palette library,
color editor, live preview, variations, history) is documented as planned in [PALETTE_STUDIO.md](PALETTE_STUDIO.md)
and [ROADMAP.md](ROADMAP.md); it is not implemented in the desktop UI yet.

## Saving and limits

- Saving does not modify `original/` or any game file.
- Imported PNG dimensions must equal the extracted sprite dimensions exactly (no resize, no new spans).
- RGBA PNG import is accepted only when every opaque colour maps unambiguously to an active palette index; the
  result is still stored as indexed PNG (no quantization).
- In GTK 3, the editor supports undo/redo, zoom, background, compare, palette selection, import, external editor
  and package build/install dialogs. The Win32 frontend builds its forms with common controls and native file
  dialogs; automated tests exercise the shared `EditorModel`.
- In-game selection/rendering of a built variation must be tested manually with the native UNI2-IM add-on; see
  the manual checklist in [MOD_BUILDING.md](MOD_BUILDING.md).

## Keyboard shortcuts (Win32 frontend)

| Shortcut | Action |
|---|---|
| `Ctrl+O` | open project folder |
| `Ctrl+S` | save sprite |
| `Ctrl+Z` / `Ctrl+Y` | undo / redo |
| `Page Up` / `Page Down` | previous / next sprite |
| `Ctrl++` / `Ctrl+-` | zoom in / out |

## Related documentation

- [PROJECT_FORMAT.md](PROJECT_FORMAT.md) — files the editor reads and writes
- [SPRITE_EXTRACTION.md](SPRITE_EXTRACTION.md), [SPRITE_RECONSTRUCTION.md](SPRITE_RECONSTRUCTION.md)
- [MOD_BUILDING.md](MOD_BUILDING.md) — assemble the Mod from built packages
- [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md) — palette formats and native UNI2-IM add-on integration
