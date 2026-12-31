# Waldstein — palettes

- Stock `.pal`: 133136 bytes, 130 rows of 256 RGBA colours (1024 bytes per row) after a 16-byte header.
- Default active project palette: row 0 of the stock `.pal` (fallback: the `.cg` embedded palette with opaque alpha).
- The `.cg` contains eight embedded 1024-byte palettes at `0x14`; the first is read as a reference.
- Transparency is always index 0, never the palette alpha byte.
- Custom palette: `uni2-sprite palette set --project DIR --pal FILE.pal` (UNI2-IM custom `.pal`) or MCP `palette_write_custom` + `palette_set_project`.
- A variation package may include `palette.pal` (optional). For every valid package under `Packs/ModSprites/<Character>/<Variation>/`, the native add-on generates a selectable single-row 1176-byte palette `Palettes/<Character>/<Variation>.pal` from `palette.pal` (preferred) or the `.cg` embedded palette (index 0 normalized to stock, alpha opaque); unrelated existing `.pal` files are never overwritten. Selecting that palette in-game activates the matching variation for that side; in battle the add-on swaps the package `.cg` in memory through a shadow palette owner (no `.cg` is written to `Mods/`), while stock/foreign selections and non-battle screens keep the original sprites. In-game pickup and shadow owner rendering are not yet verified here.

Detailed palette authoring lives in PAL Color Studio; see `docs/PALETTE_STUDIO.md`.
