# Merkava (chr006)

- Asset folder: `data/chr006/` (audit copies live outside the repository).
- Internal catalog folder name: `Merkava`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr006.cg` | 108104168 | `80ecd8cd8d3ce7d4376bc02c0331d0848da92d621dc50978a08be146bc7aff30` |
| `chr006.pal` | 133136 | `d4a29f169ff67a64809a27844a12bb428269c4a0228b341bc98e64b59b1e71c3` |
| `chr006.pat` | 1859360 | `7cf5a2b264bf401f57b9d9a9daffbcf0e40bacd7935ca081d1b42ccf84a3383a` |
| `chr006.ha6` | 529619 | `01baa3d47e062175fb6346335a4a2eee172a375bf4348c49cc940a433678612e` |

## Technical summary

- `.cg` images: 807 (807 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 660.
- Stock `.pal` rows: 130.
- Pixel bytes: 107315200; `.cg` file size: 108104168 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr006`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
