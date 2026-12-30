# Hilda (chr010)

- Asset folder: `data/chr010/` (audit copies live outside the repository).
- Internal catalog folder name: `Hilda`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr010.cg` | 55182192 | `8429e8ef4dc13335b5d68ac3c6046654a8834f59cc5555735ca2f181724368bf` |
| `chr010.pal` | 133136 | `8b2ec00326ef1cded4c4763e1cfeffe12d22773362ef5b75e710a3339a8063ad` |
| `chr010.pat` | 3505467 | `94f512e6a333139f47483eb8694f5e224a995170afb7934b2c7c842d4bec9e9a` |
| `chr010.ha6` | 664080 | `52543b776e7c422c463c968b7b68cd2ab0b4d658e1dd0188dda1b982fc9ec5ef` |

## Technical summary

- `.cg` images: 772 (772 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 2747.
- Stock `.pal` rows: 130.
- Pixel bytes: 54781952; `.cg` file size: 55182192 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr010`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
