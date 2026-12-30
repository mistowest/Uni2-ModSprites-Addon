# Vatista (chr007)

- Asset folder: `data/chr007/` (audit copies live outside the repository).
- Internal catalog folder name: `Vatista`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr007.cg` | 47200136 | `ab0e5230f3272b915c465999f7498a6353d2964c106a3a506abf8e9a1a3a5930` |
| `chr007.pal` | 133136 | `143b4b4e1e057a8c8de4d4d4328bd8ffebed84c6853024104012faad42aa1708` |
| `chr007.pat` | 1974057 | `90418c9c6f0bcf3813442931422f6e4db7587ce7b9bb8e62cb9949e87384af99` |
| `chr007.ha6` | 534764 | `5a266c495fddae21def12a9e16c03524d02146f460f533e12517ddf6009463ed` |

## Technical summary

- `.cg` images: 737 (737 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 2531.
- Stock `.pal` rows: 130.
- Pixel bytes: 46799872; `.cg` file size: 47200136 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr007`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
