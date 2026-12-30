---
name: reconstruct-and-validate
description: Validate a project, verify byte-stable .cg reconstruction and write a safe output archive.
---

# Reconstruct and validate

## Objective

Prove that a project's originals are intact and that its saved edits reconstruct a valid `.cg` byte-stably
before producing an output archive.

## Prerequisites

- A project created from original files, with or without saved edits.

## Knowledge

- The rebuilt `.cg` is the original archive with only pixel span bytes of edited images overwritten; all other
  bytes are preserved. With zero edits the output is byte-identical to the original (`no_edit_byte_identical`).
- Verification parses the rebuilt archive, validates structures and performs a second reconstruction pass
  that must be byte-stable. Fact `workflow-reconstruction`.
- `reconstruct_build` path guards reject outputs in `original/`, game character folders, or with `.ha6`/`.pat`
  extensions.
- Edits imported from a bundle are validated by `bundle_import` before being recorded; inspect the bundle with
  `bundle_inspect` (manifest hashes flag externally edited PNGs as a warning) before rebuilding.

## MCP Tools

- `project_integrity`, `reconstruct_validate`, `reconstruct_verify`, `reconstruct_build`
- `bundle_export`, `bundle_inspect`, `bundle_import`
- `format_inspect_cg`, `sprite_list`
- `knowledge_search` — look up `limitation` facts

## Procedure

1. `project_integrity`: confirm every file in `original/` matches its recorded size and SHA-256.
2. `reconstruct_validate`: confirm hash consistency, dimensional consistency of edits, and `.cg` in-place safety.
3. `reconstruct_verify`: rebuild in memory, validate rebuilt archive and run the second-pass round-trip; read
   `changed_bytes`, `edited_sprite_ids`, `rebuilt_sha256` and `roundtrip_verified`.
4. Optionally inspect with `format_inspect_cg` on the built file.
5. When transferring edits to another machine, `bundle_export` a directory/zip/tar/tgz, edit indexed PNGs in
   place, `bundle_inspect`, then `bundle_import` (`dry_run=true` first; overwrite flags only with user consent)
   and re-run the integrity/validation steps.
6. `reconstruct_build` with `output_cg_path` inside a scratch output directory, `overwrite=false` unless the
   user authorized replacing an existing file, plus `verify=true`.
7. Report the hashes and changed byte count returned by the tools.

## Examples

```json
{"name": "reconstruct_verify", "arguments": {"project_dir": "/work/character"}}
```

```json
{"name": "reconstruct_build", "arguments": {"project_dir": "/work/character",
  "output_cg_path": "/work/out/chr007.cg", "overwrite": false}}
```

## Cautions

- A rebuilt archive is for your own game installation/variation packages; never redistribute game binaries.
- Do not skip round-trip verification to save time; it is the primary correctness gate.
- `overwrite=true` replaces a user file; require consent.

## Limitations

- Verification is structural and pixel-exact against the project model; it cannot prove the running game
  accepts the archive. In-game status is *Under investigation*.
- `.ha6`/`.pat` references are not rewritten even if an edit removes art used by an animation.
- Sparse-span images can only change pixels inside stored spans; no headers/table bytes change.

## Error Handling

- Integrity failure → recreate the project from fresh originals; do not patch hashes.
- Dimensional inconsistency → revert the offending sprite (`sprite_revert`) and re-import a correct PNG.
- Build refusal (forbidden path/extension) → choose a safe scratch output path.
- Round-trip failure → stop; report the error and the edited sprite IDs.

## Validation

- `project_integrity` ok; `reconstruct_validate` ok; `reconstruct_verify` ok with `roundtrip_verified=true` and
  `unedited_roundtrip_identical=true` for unedited projects.
- `reconstruct_build` returns `changed_bytes` matching the number of altered pixels for a single-byte-per-pixel
  edit (e.g. 2 pixels → 2 bytes in the representative audit edit).

## References

- [SPRITE_RECONSTRUCTION.md](../../../docs/SPRITE_RECONSTRUCTION.md)
- [PROJECT_FORMAT.md](../../../docs/PROJECT_FORMAT.md)
- [SECURITY.md](../../../docs/SECURITY.md)
