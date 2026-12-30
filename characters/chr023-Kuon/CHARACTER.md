# Kuon (chr023)

- Asset folder: `data/chr023/` (audit copies live outside the repository).
- Internal catalog folder name: `Kuon`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr023.cg` | 77664736 | `d14a1e56333e49cd4c0fabfc10549983c579500400c4321016946c54e1c11809` |
| `chr023.pal` | 133136 | `dc1d0834592707693e9beeee2bcd67f0b8653159722a1c99fa2accdda53bfede` |
| `chr023.pat` | 7771754 | `bac3aa7b720251c779360582e4ed939148ea81e361ea6f37fd2f87af15aa59d8` |
| `chr023.ha6` | 576914 | `1618bb176f7228993a1df1811d7370b9a66398ab5dc67473bb52cae3ff2292af` |

## Technical summary

- `.cg` images: 670 (670 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 2858.
- Stock `.pal` rows: 130.
- Pixel bytes: 77144064; `.cg` file size: 77664736 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr023`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
