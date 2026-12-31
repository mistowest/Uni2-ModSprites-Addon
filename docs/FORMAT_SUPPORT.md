# Format Support

Support levels: **Full** = parsed and written under defined safety rules; **Read-only** = parsed for information only;
**Unsupported** = catalogued/blocked.

| Format | Read | Write | Notes |
|---|---|---|---|
| `.cg` (BMP Cutter3 battle sprite bank) | Full | Full for 8bpp `typeId == 0` inline-span images | in-place pixel writes only; byte-identical when no edits |
| `.pal` (stock palette, e.g. `chrNNN.pal`) | Full | Read-only in core; add-on generates selectable UNI2-IM `.pal` files under `Palettes/` from package palette or `.cg` embedded fallback | 16-byte header + 130 rows × 1024 bytes |
| `.pal` (UNI2-IM custom palette) | Full | Via package palette (1024 bytes) | created with `palette_write_custom` / `palette set` |
| `.pat` | Structural/statistics | Never | DXT5 true-colour layered atlas; read-only |
| `.ha6` | Sequences/frames/layer references | Never | names keep an ASCII preview only (Shift-JIS not decoded) |
| `.png` | 8-bit indexed + RGBA 8-bit | Indexed 8-bit + strict RGBA preview | indexed keeps palette indices |
| `project.json` | Full | Full | format 1 |
| `manifest.json` (variation package) | Full | Full | format 2, legacy format 1 readable, kind `uni2-sprite-variant` |

## `.cg` details

- Header: embedded palettes at `0x14` (eight 1024-byte palettes, R,G,B,A), image table at `0x2014`.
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
- Any gameplay file (`.txt`, scripts, move data) — never read or written as an edit target. Variation packages
  accept only three battle-owned asset targets: `data/chrNNN/chrNNN.cg` (required, first asset),
  `data/_csel/csel_chrNNN.cg` (optional) and `grpdat/Network/new/avater/ava_chrNNN.cg` (optional); `.pat`,
  `.ha6` and any other target are rejected.

## Package layout (Type B)

```
<outputRoot>/<CharacterFolder>/<VariantName>/
  manifest.json
  sprites/<chrNNN>.cg           (required battle archive, target data/chrNNN/chrNNN.cg)
  sprites/csel_chrNNN.cg        (optional, target data/_csel/csel_chrNNN.cg)
  sprites/ava_chrNNN.cg         (optional, target grpdat/Network/new/avater/ava_chrNNN.cg)
  palette.pal                   (optional, UNI2-IM palette)
```

Current packages use manifest format 2 (`manifest.json`, `sprites/...` assets and optional `palette.pal`). The
optional `csel`/`ava` archives are derived from optional original templates supplied when the project was created
(`--csel`/`--ava`): matching edits are applied to their images while every unmatched image from the template is
preserved. Legacy format 1 packages (with edited `sprites/<NNNN>.png` previews) remain readable by validation and
`tools/assemble_mod.py` compiles them to manifest format 2 before staging under
`UNI2-IM/Packs/ModSprites/<Character>/<Variation>/`; format 1 is battle-only. No `.png` files are accepted under
`Packs/ModSprites` or `Palettes` in the output.

Installed UNI2-IM layout (when the user confirms installation):

```
<UNI2-IM>/Packs/ModSprites/<CharacterFolder>/<VariantName>/{manifest.json,sprites/...,palette.pal?}
<UNI2-IM>/Palettes/<CharacterFolder>/<VariantName>.pal    (generated selectable palette, 1176 bytes)
```

For each valid package the hybrid add-on generates one selectable counted UNI2-IM palette
`Palettes/<CharacterFolder>/<VariantName>.pal` (16-byte header `{0x0000ffff,1,0,1}`, one 1024-byte RGBA row,
`UNI2IMPL` trailer with name = variation folder). The row comes from the package `palette.pal` when present,
otherwise from the `.cg` embedded palette with index 0 normalized to `(0,140,74,255)` and alpha forced opaque.
Identical existing palettes are adopted, previously managed palettes are refreshed only when unchanged, and any
unrelated or modified `.pal` collision blocks that package and preserves the file. The current add-on never
installs `Mods/data/<chrNNN>/<chrNNN>.pal` or `.cg`; legacy managed `Mods` `.pal`/`.cg` overrides from state format
1 (or older format 2 state) are removed hash-verified during migration/apply.

The hybrid UNI2-IM add-on (`UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}`)
captures the local in-game palette selection (hooks on `PaletteChoice::Apply`/`RememberFor`/`ForgetFor` and
`ColourSlotMemory::Remember` plus INI/worn polling) and, during battle only, swaps the matching validated
`sprites/<chrNNN>.cg` in memory through a shadow palette owner for the side wearing that ready generated palette
(see [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md)). Stock, foreign or empty selections, non-player owners and
the non-local online side keep the original archive; selection, character select, lobby and picker previews always
stay original, and the optional `csel`/`ava` archives are validated but never materialized. P1 and P2 resolve per
character slot/owner, so each side can wear a different variation of the same character. A single background
worker thread scans packages, verifies SHA-256, generates palettes, preloads selected battle archives and writes
`catalog.json`/`status.json`/`state.json` format 2 (palette records include `battleTarget`, `battleSource`,
`battleSha256`, `battleSize`, `active`); pre-existing unmanaged files are never overwritten or removed. Generated
palettes are suppressed from online palette/lobby sharing and only the local side may activate a variation online.
Each valid variation has a **Diagnostics** button exporting a diagnostics folder under the add-on directory (see
[DIAGNOSTICS_EXPORT.md](DIAGNOSTICS_EXPORT.md)).
