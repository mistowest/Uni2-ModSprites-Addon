# Yuzuriha (chr009)

- Asset folder: `data/chr009/` (audit copies live outside the repository).
- Internal catalog folder name: `Yuzuriha`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr009.cg` | 54145888 | `9a0d22c61a1933f6f557661306e6ccc1aefdd73edd450f64e02cc69c4b524384` |
| `chr009.pal` | 133136 | `31d9760c40d0fc7eac6af6d836ae5a4ddbb380a83e6d348acb1f5483618d3f9c` |
| `chr009.pat` | 1980355 | `2143d7575c92f1ab96cc841dc7e78e8c0a68e0f1155cfc8295a27924f78d9b4e` |
| `chr009.ha6` | 518793 | `7c96da451ab83361aeb343a930dacd1a884013e0310e5541bfb0731e46bd985e` |

## Technical summary

- `.cg` images: 689 (689 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 974.
- Stock `.pal` rows: 130.
- Pixel bytes: 53707776; `.cg` file size: 54145888 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr009`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
