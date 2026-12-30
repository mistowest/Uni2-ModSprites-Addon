# Hyde (chr000)

- Asset folder: `data/chr000/` (audit copies live outside the repository).
- Internal catalog folder name: `Hyde`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr000.cg` | 44380088 | `ad5e18c6c63c92c2ebe41dd3f47ba60e6e23ea7067207fe9fcbe4629fb821ffc` |
| `chr000.pal` | 133136 | `54ff3bba34334bed173e7227751eae0a1e4e48b990ca3b73c8162ded6c4a1541` |
| `chr000.pat` | 2592641 | `0185486654d147001a8171521ec5fdf1acad9f53147288f5872ecbe448928528` |
| `chr000.ha6` | 467452 | `d6e0633b0a50f9520b70352f57febfd41433b879de202173f5761595d15786a8` |

## Technical summary

- `.cg` images: 679 (679 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 714.
- Stock `.pal` rows: 130.
- Pixel bytes: 43988992; `.cg` file size: 44380088 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr000`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
