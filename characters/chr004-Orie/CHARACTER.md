# Orie (chr004)

- Asset folder: `data/chr004/` (audit copies live outside the repository).
- Internal catalog folder name: `Orie`.
- Automated status: **Supported (automated)** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `chr004.cg` | 62868624 | `d0a521a30ad3372d80c0752095145cc12495db4cc28620306cc71d52312da8a5` |
| `chr004.pal` | 133136 | `a1c8b42ed23b795369a3122bc128f47c9beb0f3d817c05f6a854c6afb9b1c92e` |
| `chr004.pat` | 1712244 | `41e6dc6b10f1bc4988dd36c7c8e7d4905b7d3fd021d20cfec0f488bfe9f510a7` |
| `chr004.ha6` | 448203 | `d1acc9ce6ce56d8be920dd286a9a0b8e98c23686f38325a9d0e51dbaf4dd5619` |

## Technical summary

- `.cg` images: 759 (759 editable, 0 unsupported, 0 unused).
- `.ha6` sequences: 1000; `.pat` layer uses: 513.
- Stock `.pal` rows: 130.
- Pixel bytes: 62388224; `.cg` file size: 62868624 bytes.
- `inPlaceSafe`: true (overlapping spans: 0, out of bounds: 0).

Sources: `knowledge/index.json` (fact `character-chr004`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
