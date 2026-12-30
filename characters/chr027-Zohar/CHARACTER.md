# Zohar (chr027)

- Asset folder: `data/chr027/` (audit copies live outside the repository).
- Internal catalog folder name: `Zohar`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr027.cg` | 66107192 | `991f74e28cbf105b8182bcc43bbf0542c6d69538a8fe715736697d3e676688a7` |
| `chr027.pal` | 133136 | `b659bc5fc7acde868bbee0ce101f753fdf2c50a879f0ae039b40438a425fe7cf` |
| `chr027.pat` | 6033489 | `d8fd4de4f2d3155d8b560a67176b4757163aa72d09762339663024e475a3068d` |
| `chr027.ha6` | 572520 | `167117c7df085b9c714142aac9eac740dcfe65efaf2edd82ad97fcb1ea3ab590` |

## Technical summary

- `.cg` images: 899 (899 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 726.
- Stock `.pal` rows: 130.
- Pixel bytes: 65625088; `.cg` file size: 66107192 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr027`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
