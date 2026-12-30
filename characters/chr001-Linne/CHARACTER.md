# Linne (chr001)

- Asset folder: `data/chr001/` (audit copies live outside the repository).
- Internal catalog folder name: `Linne`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr001.cg` | 31528584 | `1014a48ea668a0aa1a1b7d48a510f7ad4f1e532f45bc2527d26a3dd15f0b6064` |
| `chr001.pal` | 133136 | `7d1efc20c854328c7c59ed4000d756ca90d9c5126fc68f4b28c6ee515ce70b60` |
| `chr001.pat` | 1585406 | `5fef6ee26f8eca2209f9c075fafb514e9f60ac97f5c3a44b5e8e94caa6557c62` |
| `chr001.ha6` | 458689 | `f1d74cf28999d8eb5c574687db1b1eb2050ede9df100a7b9d35f7d5b671ff84f` |

## Technical summary

- `.cg` images: 669 (669 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 564.
- Stock `.pal` rows: 130.
- Pixel bytes: 31216640; `.cg` file size: 31528584 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr001`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
