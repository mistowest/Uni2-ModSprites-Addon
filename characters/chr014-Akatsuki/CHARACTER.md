# Akatsuki (chr014)

- Asset folder: `data/chr014/` (audit copies live outside the repository).
- Internal catalog folder name: `Akatsuki`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr014.cg` | 38389200 | `ee0653b2e2ac07c96d8780375d442e1e6bf4a67571b3cc655e37ce41ed84e5ba` |
| `chr014.pal` | 133136 | `69ceb82fd964e4177af896065ae6d23fc8a17d37e8226a6462286fa2a6efc9d6` |
| `chr014.pat` | 3813381 | `6a170152c596850942f73025e6d86109290ac4f4f84934d7294f4a4b176c520f` |
| `chr014.ha6` | 444332 | `03de06e4656f8028359afcb64e037c6345e33c080952eecec2b9404bc258e76b` |

## Technical summary

- `.cg` images: 623 (623 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 1059.
- Stock `.pal` rows: 130.
- Pixel bytes: 38070272; `.cg` file size: 38389200 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr014`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
