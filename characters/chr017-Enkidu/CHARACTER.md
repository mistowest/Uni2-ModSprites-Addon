# Enkidu (chr017)

- Asset folder: `data/chr017/` (audit copies live outside the repository).
- Internal catalog folder name: `Enkidu`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr017.cg` | 66480512 | `d653e25d3c219bd4c9a6d1e38bd24ce161ff5221e1055054f8cabe9edcae1423` |
| `chr017.pal` | 133136 | `35b488c6b57dd0b69f7ede864ca7231cfd24a96279a87ee0c1d8dbaa923935f1` |
| `chr017.pat` | 3591766 | `20e19d3fa14c558f051f178dba60f5ea9c618dc2ae81dec715814b31cd9b077d` |
| `chr017.ha6` | 461160 | `f8bc3ada40290293241ec5821eeed78b672aa052d88a10f3a30dbf4a024e8e42` |

## Technical summary

- `.cg` images: 723 (723 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 857.
- Stock `.pal` rows: 130.
- Pixel bytes: 66021376; `.cg` file size: 66480512 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr017`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
