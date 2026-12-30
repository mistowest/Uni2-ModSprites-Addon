# Mika (chr021)

- Asset folder: `data/chr021/` (audit copies live outside the repository).
- Internal catalog folder name: `Mika`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr021.cg` | 53220944 | `fe7941e5a6a3aa6ef3dee38d4debf4e6186e0cc88b8f1150ad559041eee245f6` |
| `chr021.pal` | 133136 | `89666e938d98c95398e0c68441c4e9ee88033ac566888eef5888b03076341735` |
| `chr021.pat` | 3157923 | `1a0839fabbfa9f9f684576530c06d59c4e1a0c90c4ebb18d1d83aa837f907545` |
| `chr021.ha6` | 491972 | `6de76a8b76562244b3e736d0cb7cdb7c074da663e32390f90844c3349a805cc7` |

## Technical summary

- `.cg` images: 603 (603 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 542.
- Stock `.pal` rows: 130.
- Pixel bytes: 52839424; `.cg` file size: 53220944 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr021`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
