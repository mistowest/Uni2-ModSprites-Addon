# Ogre (chr025)

- Asset folder: `data/chr025/` (audit copies live outside the repository).
- Internal catalog folder name: `Ogre`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr025.cg` | 66358928 | `727833bc82cba774d4d472e4b0e46e14229bfbd9c18cbd996c98949c4ade58be` |
| `chr025.pal` | 133136 | `58feb2888c826ae2e82f6def71c20b68fdfadf5ae42b006ff55ca9e7565e1c97` |
| `chr025.pat` | 3605528 | `0aa48155688c3c3ba75aa0a72911527b5ee02fc4834bccfad8f548fcc3399967` |
| `chr025.ha6` | 505215 | `5b899c59576f9f3d65805fea0b574a1943a80f5b275bdc189f1a069e5c7a2801` |

## Technical summary

- `.cg` images: 755 (755 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 925.
- Stock `.pal` rows: 130.
- Pixel bytes: 65873920; `.cg` file size: 66358928 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr025`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
