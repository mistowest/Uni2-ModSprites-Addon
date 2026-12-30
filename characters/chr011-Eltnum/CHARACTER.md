# Eltnum (chr011)

- Asset folder: `data/chr011/` (audit copies live outside the repository).
- Internal catalog folder name: `Eltnum`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr011.cg` | 34342992 | `b945e9d47f5763a9fac610cf6bfdd0022521b29a0b46910f70472320dc8459a6` |
| `chr011.pal` | 133136 | `21be7353a94b73afb3e4ca9c2a4bd832bc8dd3513c034064b8d5befbcaab35f9` |
| `chr011.pat` | 2303159 | `67831e9999c8237d3b830af2fdeefaaf00e63c19e3f7e93023cb8c6d9ebbbb03` |
| `chr011.ha6` | 487346 | `da962e5804815cb6039c97187a7ab454002e863167c82d2288a28b675dc6f214` |

## Technical summary

- `.cg` images: 654 (654 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 774.
- Stock `.pal` rows: 130.
- Pixel bytes: 34039808; `.cg` file size: 34342992 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr011`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
