# Byakuya (chr013)

- Asset folder: `data/chr013/` (audit copies live outside the repository).
- Internal catalog folder name: `Byakuya`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr013.cg` | 32503840 | `fbbb5f7f15abbfb2f7812d7517fcb8f7d9f25fbb39cf2049e2e8114ab3f7bf79` |
| `chr013.pal` | 133136 | `ec2e8682a3684fddb3f9f50ff22b326799648b0539de08f7cedba5b8efe43c08` |
| `chr013.pat` | 4867785 | `9cbfeba79ef1b1cd8344b23484c20cd5b1e8f1bb58fc1a4c3758375352af1afc` |
| `chr013.ha6` | 486295 | `4a83b6d9655cfc77b9f907422c1c912c2de994c90fd546d9611681982801bf49` |

## Technical summary

- `.cg` images: 650 (650 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 3009.
- Stock `.pal` rows: 130.
- Pixel bytes: 32222208; `.cg` file size: 32503840 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr013`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
