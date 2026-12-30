# Carmine (chr003)

- Asset folder: `data/chr003/` (audit copies live outside the repository).
- Internal catalog folder name: `Carmine`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr003.cg` | 39100136 | `00687ea9ac266fc7d0c2de9e03acfedadc0a5c1fbd5944d29247dbc611eecba2` |
| `chr003.pal` | 133136 | `381d9bd19158a0082ebb46b1515e4fd909989e53d1e759cb06af64b6bb1d1b56` |
| `chr003.pat` | 4112173 | `6d683e538098696db9a81c0aa3516d589bca4d7e55b3062ce9bff33dfbf4b170` |
| `chr003.ha6` | 505199 | `67f218c474ee82131e1f1ffd225f463a0e9d220779d614c55315cba73245e55a` |

## Technical summary

- `.cg` images: 667 (667 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 1272.
- Stock `.pal` rows: 130.
- Pixel bytes: 38781952; `.cg` file size: 39100136 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr003`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
