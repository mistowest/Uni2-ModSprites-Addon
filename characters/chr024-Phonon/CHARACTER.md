# Phonon (chr024)

- Asset folder: `data/chr024/` (audit copies live outside the repository).
- Internal catalog folder name: `Phonon`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr024.cg` | 32705048 | `42f05b13135e93e968a8850d6b8fbf52ae5e103640ce965e6a1fc47d818b6740` |
| `chr024.pal` | 133136 | `4018b12ba32e4024e5b55d6e88ae3e37eceb3c6945fd15db7813907b540c2df0` |
| `chr024.pat` | 2024321 | `bae97eaf9f12cd8503cc4f7922d090a7062ec139e9cb500f401a366a2154a095` |
| `chr024.ha6` | 514039 | `33d263046e20ed6813ca6b10b443ad365539388edf2c77e44c24d41ee6e8f67d` |

## Technical summary

- `.cg` images: 652 (652 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 1392.
- Stock `.pal` rows: 130.
- Pixel bytes: 32419840; `.cg` file size: 32705048 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr024`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
