# Chaos (chr015)

- Asset folder: `data/chr015/` (audit copies live outside the repository).
- Internal catalog folder name: `Chaos`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr015.cg` | 51940832 | `f5b3fbd4c8f57cefae8e75f2f755b08e84358f7a83f3876e2d3a4c4f7c090024` |
| `chr015.pal` | 133136 | `7faba9332d56df6d038323a02449f793300feb6fbfa30fc265cd37b5d1f72804` |
| `chr015.pat` | 3619869 | `9302a7c35f3824e780321662b638ab70fb10e8da671023744634c464a3fcad4f` |
| `chr015.ha6` | 576706 | `f00c103c73d2e601ad77382f1ba01adc368cb835a68eb5b08c797a59f2ccbf14` |

## Technical summary

- `.cg` images: 732 (732 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 840.
- Stock `.pal` rows: 130.
- Pixel bytes: 51527680; `.cg` file size: 51940832 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr015`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
