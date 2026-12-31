---
name: safety-and-validation
description: Apply the project's safety invariants and validation gates before any write, install or report.
---

# Safety and validation

## Objective

Keep every action reversible and evidence-based: protect game files, project originals and user outputs, and
validate before claiming success.

## Prerequisites

- A project folder created by `project_create` or the CLI.
- Access to `uni2-mcp` (read-only knowledge tools work without a project).

## Knowledge

- Originals are copied into `original/` and hashed in `project.json`; they are never rewritten.
- Reconstruction writes only pixel span bytes of edited images into a copy of the original `.cg`; headers,
  tables, names, unused bytes and all other files are preserved. Fact `workflow-reconstruction`.
- `.ha6`, `.pat` and gameplay files are read-only (`limitation-readonly-ha6-pat`).
- Write guards reject output into `original/`, game `data/chrNNN` folders, and `.ha6`/`.pat` targets.
- Game discovery and project import are read-only for game files and refuse creating projects inside the game
  root, `data/chrNNN` or `UNI2-IM`. Bundle export/import reject unsafe archive entries and require explicit
  overwrite plus confirmation flags before replacing output or existing edits.
- `bundle_validate` is read-only (`writes_performed=false`): it reports every bundle, manifest, palette and
  per-sprite issue against a project, including RGBA diagnostics, outside-span pixels and the `.cg` write probe,
  without modifying the project, bundle or game files. Fact `workflow-bundle-validation`.
- Installs require explicit `confirm=true` and create timestamped backups under the state directory.
- The native add-on never writes `.cg` or `.pal` files under `UNI2-IM/Mods/`; selected variations are rendered
  only in battle through in-memory per-side shadow palette owners, and package `csel`/`ava` assets are validated
  but never materialized. Unrelated `Mods/` files are never overwritten or removed.
- Automated tests, the hybrid add-on unit/smoke tests (including the `menu.lua` contract and csel/ava asset tests)
  and static PE checks are **not** in-game validation; in-game status stays *Under investigation*.

## MCP Tools

- `project_integrity`, `reconstruct_validate`, `reconstruct_verify` — read-only checks
- `variation_validate`, `bundle_validate`, `bundle_inspect` — unit/package/bundle validation
- `game_list_characters` — read-only game discovery
- `audit_tail` — review recorded write calls
- `knowledge_get_limitations`, `knowledge_search` — evidence lookup
- `variation_install`, `reconstruct_build`, `game_import_character`, `bundle_export`, `bundle_import` — guarded
  writes (only with authorization and explicit overwrite confirmation where required)

## Procedure

1. Before writing: confirm the target folder is a scratch/work location, never the game directory or `original/`.
2. Run `project_integrity` and `reconstruct_validate`.
3. After edits, run `reconstruct_verify`; require `roundtrip_verified` and byte-stable second pass.
4. Validate built packages with `variation_validate` (manifest, hashes, allowed targets, archive parse) and
   imported bundles with `bundle_validate` (every rules/sprite issue, read-only) before `bundle_import`.
5. Ask the user before `reconstruct_build` to a pre-existing path (`overwrite=true`), before
   `variation_install` (`confirm=true`), and before bundle export/import overwrite flags
   (`overwrite`+`confirm_overwrite`, `allow_overwrite`+`confirm_overwrite`).
6. Review recent write calls with `audit_tail` when investigating an unexpected file.
7. Report only what the tools returned; leave in-game rows as *Under investigation* until a manual test is logged.

## Examples

```json
{"name": "reconstruct_verify", "arguments": {"project_dir": "/work/character"}}
```

```json
{"name": "variation_validate", "arguments": {"package_dir": "/work/packages/Character/Variant"}}
```

## Cautions

- Do not pass user-supplied paths to the game's `data/` folder as outputs.
- Do not bypass a rejected import, validation failure or refused overwrite by editing files manually.
- `overwrite=true` and `confirm=true` are destructive-adjacent choices; get explicit authorization.

## Limitations

- The sandbox cannot prevent a user with filesystem access from editing project files outside the tools.
- Backup/restore covers installed variation folders, not arbitrary files.
- In-game behavior (hybrid add-on loading, background worker responsiveness, local palette selection hooks,
  battle shadow palette owner rendering/pre-creation, per-side P1/P2 swap, selection/lobby original previews,
  online suppression, reload timing) is not verified in this environment.

## Error Handling

- Any integrity or round-trip failure stops the pipeline; report the exact tool error and fix the cause.
- Failed package validation means do not install or stage it into the Mod.
- Rejected bundle archives (unsafe paths, duplicates, symlinks, encryption, bad CRCs, gzip issues) and rejected
  game project locations must not be bypassed; re-export or pick a fresh external folder.
- If an install partially fails, use `variation_list` to inspect backups and `variation_restore_backup` with
  confirmation.

## Validation

- `project_integrity` ok; `reconstruct_validate` ok; `reconstruct_verify` ok with `roundtrip_verified=true`.
- `variation_validate` ok for every package before install or Mod assembly.
- Audit log shows expected write calls only.

## References

- [SECURITY.md](../../../docs/SECURITY.md)
- [AI_SECURITY.md](../../../docs/AI_SECURITY.md)
- [SPRITE_RECONSTRUCTION.md](../../../docs/SPRITE_RECONSTRUCTION.md)
- [ROADMAP.md](../../../docs/ROADMAP.md)
