# Seth (chr008)

- Asset folder: `data/chr008/` (audit copies live outside the repository).
- Internal catalog folder name: `Seth`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr008.cg` | 42905168 | `7a09617a4df15bcdef8f224e0aa999d3b0f0483a3ff4e5806c439a45b8c20372` |
| `chr008.pal` | 133136 | `92e947dfcc1655010122765badf552ddb377e9c72c786b5224786409956965af` |
| `chr008.pat` | 3103799 | `81107e7d8e05c86862cec526976315c73dde953b458a62d7c7c92ef62f94cea2` |
| `chr008.ha6` | 506781 | `3f5ff63b2c7dfa0805a667f7e7177139d4907fd07cb9a0e1560150c5c238525b` |

## Technical summary

- `.cg` images: 633 (633 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 645.
- Stock `.pal` rows: 130.
- Pixel bytes: 42551296; `.cg` file size: 42905168 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr008`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
