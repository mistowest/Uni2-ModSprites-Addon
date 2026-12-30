# Waldstein — palettes

- Stock `.pal`: 133136 bytes, 130 rows of 256 RGBA colours (1024 bytes per row) after a 16-byte header.
- Default active project palette: row 0 of the stock `.pal` (fallback: the `.cg` embedded palette with opaque alpha).
- The `.cg` contains eight embedded 1024-byte palettes at `0x14`; the first is read as a reference.
- Transparency is always index 0, never the palette alpha byte.
- Custom palette: `uni2-sprite palette set --project DIR --pal FILE.pal` (UNI2-IM custom `.pal`) or MCP `palette_write_custom` + `palette_set_project`.
- A variation package may include `palette.pal` (optional). The native add-on validates it, synthesizes the 130-row game `.pal` and installs it atomically with the `.cg` at `Mods/data/chrNNN/chrNNN.pal`; unmanaged `.cg`/`.pal` files block the pair. In-game pickup of `.pal` is not yet verified here.

Detailed palette authoring lives in PAL Color Studio; see `docs/PALETTE_STUDIO.md`.
