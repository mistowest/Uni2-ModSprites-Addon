# Tsurugi (chr019)

- Asset folder: `data/chr019/` (audit copies live outside the repository).
- Internal catalog folder name: `Tsurugi`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr019.cg` | 75895592 | `55b8d6f4cf3b7471f0241987c7939a5c6605d8daf1c166b20d1abb601ca2b259` |
| `chr019.pal` | 133136 | `3006893ed38d972ff2d317c6b1502b19f7be3de9dbe9727c49a3550e8eb0599a` |
| `chr019.pat` | 4172286 | `8609d8e74e54a93a29d1027b9a544a197ea96834f7032b33d933f3590181b5e2` |
| `chr019.ha6` | 416719 | `b78678ab7cde763c73c1cad78d2fe47395036e8ee999dabb59039f623c731279` |

## Technical summary

- `.cg` images: 748 (748 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 456.
- Stock `.pal` rows: 130.
- Pixel bytes: 75381760; `.cg` file size: 75895592 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr019`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
