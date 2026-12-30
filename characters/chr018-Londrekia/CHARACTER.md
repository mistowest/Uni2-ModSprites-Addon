# Londrekia (chr018)

- Asset folder: `data/chr018/` (audit copies live outside the repository).
- Internal catalog folder name: `Londrekia`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr018.cg` | 51209984 | `c88104b03782298c67157ee6ded3cdd6e2e3ac76cd953e0c800ad3db45b779ab` |
| `chr018.pal` | 133136 | `201cb54b272eff1170140f7a0e1d09c447ecb74c5cc693c7dbd14dce4ac15267` |
| `chr018.pat` | 4023649 | `7bd24bcf721613674af7eb55da579cb0f453bf667fce515f13fea996eeaac2bb` |
| `chr018.ha6` | 547150 | `ecbe6e27b02b39a9f8673b371919e9449a1553decbd52dd516abbc1decaf240c` |

## Technical summary

- `.cg` images: 717 (717 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 2909.
- Stock `.pal` rows: 130.
- Pixel bytes: 50784256; `.cg` file size: 51209984 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr018`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
