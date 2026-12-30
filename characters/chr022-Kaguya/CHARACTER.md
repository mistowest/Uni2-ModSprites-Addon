# Kaguya (chr022)

- Asset folder: `data/chr022/` (audit copies live outside the repository).
- Internal catalog folder name: `Kaguya`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr022.cg` | 68038872 | `6b2e399ff5cbefe38462e41602216236c07a2d09ba067bd5787f5e17ef188d5e` |
| `chr022.pal` | 133136 | `03af1c365f931ccb92b7dc7da965549b15515012e1904812474a1da35452c849` |
| `chr022.pat` | 2379338 | `6cc39295d49c20aa2299a4903b19b9785b945edd9e054d29156fd29933220c3f` |
| `chr022.ha6` | 492588 | `ecb80ae6e3adbe77cf220fbd5f9b2aa204245ae2fc8b9235ed24e8a3ca28ada5` |

## Technical summary

- `.cg` images: 775 (775 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 471.
- Stock `.pal` rows: 130.
- Pixel bytes: 67555328; `.cg` file size: 68038872 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr022`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
