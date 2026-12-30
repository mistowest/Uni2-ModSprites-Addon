# Waldstein (chr002)

- Asset folder: `data/chr002/` (audit copies live outside the repository).
- Internal catalog folder name: `Waldstein`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr002.cg` | 143221416 | `e53923e898a022cc2479ec0744cd7550f4836bd4d9f1cdd67d71b920cd7d8c7d` |
| `chr002.pal` | 133136 | `45cbd8bd2e11db47e5007c0bbf52411450cee25609ec95092279f8013be18cb0` |
| `chr002.pat` | 1351263 | `b06f82cd11abdaa8e90cd96ef92c5e0dbb697caabb5dd0bf92402fa971c845e6` |
| `chr002.ha6` | 504559 | `209c27c746e875af34f329bd160b2e357db785511d730c29535295050dca322e` |

## Technical summary

- `.cg` images: 644 (644 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 471.
- Stock `.pal` rows: 130.
- Pixel bytes: 142373888; `.cg` file size: 143221416 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr002`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
