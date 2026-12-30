# Nanase (chr012)

- Asset folder: `data/chr012/` (audit copies live outside the repository).
- Internal catalog folder name: `Nanase`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr012.cg` | 41561608 | `19c9da9f46b5747bf0e6c98324ebe15daa36bf265441aa609aec692416b680ae` |
| `chr012.pal` | 133136 | `fe8d4ecb4617f7815af3784886e9d373e870c8a003595817c9c901bb19ae4713` |
| `chr012.pat` | 2494564 | `4c197b19181291bd69415f4055a26d6fbab600f88b95b5b67c71604bd7ac432c` |
| `chr012.ha6` | 489568 | `18443cce09f21f5779b7eb724186df905f98cb25101caaf3e8a154bf8ae64826` |

## Technical summary

- `.cg` images: 636 (636 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 797.
- Stock `.pal` rows: 130.
- Pixel bytes: 41195520; `.cg` file size: 41561608 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr012`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
