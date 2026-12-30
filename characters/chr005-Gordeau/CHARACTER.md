# Gordeau (chr005)

- Asset folder: `data/chr005/` (audit copies live outside the repository).
- Internal catalog folder name: `Gordeau`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr005.cg` | 68545120 | `383defb6d466117a9d1dab02688ea9c5ad00389302622c9947cc31575afcb2b9` |
| `chr005.pal` | 133136 | `c61da5cc4b2a94822074b501dc4316698a48ab14e0ebfd46c46b67b94f2a82c8` |
| `chr005.pat` | 1334920 | `6e1b708486149929cebde35ce79bf447c43c80d2d2550b726c2f57e68dd7e257` |
| `chr005.ha6` | 456058 | `8dea4cbcdc04a102dac2c6972b62bca52081004de545db873fe00af283410f3c` |

## Technical summary

- `.cg` images: 807 (807 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 556.
- Stock `.pal` rows: 130.
- Pixel bytes: 68007936; `.cg` file size: 68545120 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr005`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
