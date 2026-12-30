# Wagner (chr016)

- Asset folder: `data/chr016/` (audit copies live outside the repository).
- Internal catalog folder name: `Wagner`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr016.cg` | 57445256 | `7ae701bdf90d725fc410e7a04e578735e251c928289624c0c2f9e524faa9fabd` |
| `chr016.pal` | 133136 | `7ce7f3ce0c69bbfacdbcb50bbf1c4a241caa26c8d92b7f7737665dc8739367f7` |
| `chr016.pat` | 3949224 | `54ffe8bccec010fd9f8d362e89ecc4883e840788846b3b48c22c73106adf0b76` |
| `chr016.ha6` | 636393 | `e797604f5b93211aea1a5dce147aff832d4e663427ef81e6477f10cf5902d9c2` |

## Technical summary

- `.cg` images: 714 (714 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 1713.
- Stock `.pal` rows: 130.
- Pixel bytes: 57020416; `.cg` file size: 57445256 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr016`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
