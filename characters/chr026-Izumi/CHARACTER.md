# Izumi (chr026)

- Asset folder: `data/chr026/` (audit copies live outside the repository).
- Internal catalog folder name: `Izumi`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr026.cg` | 60718328 | `fb42a09e743e14771d72943f6871456a8ee2a08e57f1c6b7f9bd81589910a182` |
| `chr026.pal` | 133136 | `c9021cd62394e7d383ab9dc3a9ca167e8e75f24ec1d2d7457498a8446088e1b2` |
| `chr026.pat` | 3543866 | `66a715f5db5b99aaf2458139ef3a0574fd0a9e2d107da7168a094ea5d46a2062` |
| `chr026.ha6` | 512744 | `a73a128101bbbfef67615cc1f9646359a01122c4f9c1ec9a9f623239d6365961` |

## Technical summary

- `.cg` images: 1598 (1598 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 726.
- Stock `.pal` rows: 130.
- Pixel bytes: 60132352; `.cg` file size: 60718328 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr026`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
