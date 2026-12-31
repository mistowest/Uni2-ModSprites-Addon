# Izumi — validation report

Run: `uni2-sprite-audit` (headless, disposable project per character, never writes to original files). The values below are copied from the audit report.

| Check | Result |
|---|---|
| Create project + copy/hash originals | `create_ok=true` |
| Extraction | `extract_ok=true` — 1598 extracted, 0 already present, 0 unsupported |
| Project integrity | `integrity_ok=true` |
| No-edit round-trip | `no_edit_round_trip=true`, byte-identical `true` |
| Unchanged import | `unchanged_import_ok=true`, changed `false` |
| Representative edit (2 pixels) | sprite 1446 (`999_010.bmp`): `edit_import_ok=true`, changed pixels 2, `edits_index_ok=true` |
| Reconstruction | `reconstruct_ok=true`, `validate_rebuilt_ok=true`, round-trip `true`, changed bytes 2 |
| Dimension change rejection | `dimension_change_rejected=true` |
| Revert | `revert_ok=true`, clean `true` |
| Type B package | `package_built=true`, `package_valid=true`, manifest format 2, sprites 1 |
| Rebuilt `.cg` SHA-256 | `3716f419888d19446461246507f0f057e88410e73a44b201975e9d753d07b295` |

## Compatibility matrix (this character)

| Stage | State |
|---|---|
| File discovery | Confirmed by automated test |
| Extraction | Confirmed by automated test |
| Editing | Confirmed by automated test |
| Import | Confirmed by automated test |
| Reconstruction | Reconstruction validated |
| UNI2-IM add-on integration | Under investigation (unit/smoke tested; not loaded inside the game here) |
| In-game validation | Under investigation |

Manual test still pending: install the add-on and a variation, launch the game, select the generated palette for the character, confirm `status.json`/the menu shows the active battle variation and a preloaded shadow owner, then check battle rendering, original selection/lobby previews, animations, transparency and leaving/re-entering the match. Checklist in `docs/MOD_BUILDING.md`.
