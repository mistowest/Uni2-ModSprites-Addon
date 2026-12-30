# Format Support

Support levels: **Full** = parsed and written under defined safety rules; **Read-only** = parsed for information only;
**Unsupported** = catalogued/blocked.

| Format | Read | Write | Notes |
|---|---|---|---|
| `.cg` (BMP Cutter3 battle sprite bank) | Full | Full for 8bpp `typeId == 0` inline-span images | in-place pixel writes only; byte-identical when no edits |
| `.pal` (stock palette, e.g. `chrNNN.pal`) | Full | Read-only in core; add-on synthesizes a counted `.pal` from a package palette | 16-byte header + 130 rows × 1024 bytes |
| `.pal` (UNI2-IM custom palette) | Full | Via package palette (1024 bytes) | created with `palette_write_custom` / `palette set` |
| `.pat` | Structural/statistics | Never | DXT5 true-colour layered atlas; read-only |
| `.ha6` | Sequences/frames/layer references | Never | names keep an ASCII preview only (Shift-JIS not decoded) |
| `.png` | 8-bit indexed + RGBA 8-bit | Indexed 8-bit + strict RGBA preview | indexed keeps palette indices |
| `project.json` | Full | Full | format 1 |
| `manifest.json` (variation package) | Full | Full | format 2, legacy format 1 readable, kind `uni2-sprite-variant` |

## `.cg` details

- Header: embedded palettes at `0x14` (eight 1024-byte palettes, B,G,R,A), image table at `0x2014`.
- Each image: name, canvas size, bounds rectangle, type id, bpp, alignment (span) list.
- Pixels inside spans are raw palette indices; pixels outside spans are implicitly transparent (index 0) and have no
  storage. Index 0 is always transparent.
- Writable only when: `bpp == 8`, `typeId == 0`, all spans inline, `copyFlag == 0`, no overlaps, no out-of-bounds.
  Otherwise `inPlaceSafe` is false and reconstruction/packaging is refused.
- Stock result across all 28 characters: 603–1598 images per file, 0 unsupported images, 0 unused images, 0 overlaps,
  0 out-of-bounds spans, `inPlaceSafe=true`.

## `.pat` and `.ha6`

Both are parsed read-only. `.pat` contributes `pat_layer_uses` statistics. `.ha6` contributes sequences (`id`, ASCII
name preview, frame count, total duration, cg/pat layer counts, sprite ids). Known `.ha6` tags: `ATBC`, `ATRF`
(4-byte payload), `ATS3`, `ATS5`, `ATS6` (0-byte payload). `PPTP` (seen in parts 992+) is counted but its semantics are
not decoded. Raw non-ASCII names are not emitted directly into JSON (to keep UTF-8 valid).

## Unsupported / unknown

- `.cg` encodings other than 8bpp typeId 0 inline spans.
- Shift-JIS/CP932 decoding of `.ha6` names.
- `PPTP` semantics.
- `.pat` editing (out of scope; never allowed).
- Any gameplay file (`.txt`, scripts, move data) — never read or written as an edit target. Variation packages reject
  any asset target other than `data/chrNNN/chrNNN.cg`.

## Package layout (Type B)

```
<outputRoot>/<CharacterFolder>/<VariantName>/
  manifest.json
  sprites/<chrNNN>.cg
  palette.pal             (optional, 1024-byte UNI2-IM palette)
```

Current packages use manifest format 2 (`manifest.json`, `sprites/<chrNNN>.cg` and optional `palette.pal`).
Legacy format 1 packages (with edited `sprites/<NNNN>.png` previews) remain readable by validation and
`tools/assemble_mod.py` compiles them to manifest format 2 before staging under `UNI2-IM/Palettes/`.

Installed UNI2-IM layout (when the user confirms installation):

```
<UNI2-IM>/Palettes/<CharacterFolder>/<VariantName>/{manifest.json,sprites/...,palette.pal?}
```

The package `palette.pal` is validated by the add-on and, when the package is selected, synthesized into a
game-counted 130-row `.pal` (133136 bytes, alpha 255) installed atomically with the `.cg` at
`Mods/data/<chrNNN>/<chrNNN>.pal`. Only the battle palette is overridden; `_csel/<chrNNN>.pal` and
`_coloredit/<chrNNN>.pal` are never written, and a pre-existing unmanaged `.cg` or `.pal` blocks the pair.

The hybrid UNI2-IM add-on (`UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}`)
copies the selected `sprites/<chrNNN>.cg` (and the synthesized `.pal` when declared) to
`Mods/data/<chrNNN>/<chrNNN>.cg` / `.pal`, writes `catalog.json` for the `F1 -> Mod` **Sprite Variations** window
and tracks managed overrides in `UNI2-IM/Addons/Uni2-ModSprites-Addon/state.json`; pre-existing unmanaged files are
never overwritten. Selection changes from the menu or settings are applied live without restarting the game, and
each valid variation has a **Diagnostics** button exporting a diagnostics folder under the add-on directory (see
[DIAGNOSTICS_EXPORT.md](DIAGNOSTICS_EXPORT.md)). See [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md).
