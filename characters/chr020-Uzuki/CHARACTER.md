# Uzuki (chr020)

- Asset folder: `data/chr020/` (audit copies live outside the repository).
- Internal catalog folder name: `Uzuki`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr020.cg` | 65167968 | `a0491bf5de496bcab730f8205d5dd48b571298caaced3cd883bc11bdb22c23fc` |
| `chr020.pal` | 133136 | `7899158934110a8b062e23ce82e0a33127d602612d4a90fe0b6d3d900b25a658` |
| `chr020.pat` | 12728339 | `6f4fa2a1d99bf7b286293f40f1115165089738ff2438de1375e87d5553a9b9b5` |
| `chr020.ha6` | 540747 | `92ba65ebc331061fc223759221d6568c06566469bfc0848b18f62cf08e69d02f` |

## Technical summary

- `.cg` images: 807 (807 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 1320.
- Stock `.pal` rows: 130.
- Pixel bytes: 64679936; `.cg` file size: 65167968 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr020`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
