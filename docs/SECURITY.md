# Security and Safety Model

The tool edits real files inside game-adjacent folders. Safety is enforced by the core, the CLI, the MCP
servers and the Mod assembly rather than by user discipline alone.

## Safety invariants

1. **Source files are read-only.** `project create` copies originals into the project and records SHA-256
   hashes; the source folder is never a write target. Project loading and `validate` re-hash `original/` and
   fail on tampering.
2. **Game folder is never a core write target.** The core refuses to write reconstructed `.cg` outputs to
   `data/chrNNN` paths, `original/` folders, `.ha6` or `.pat` files. Only explicit, validated package paths,
   project paths or install targets are written.
3. **Variation packages are allow-listed.** Format 2 packages may contain only
   `manifest.json`, optional `palette.pal` and `sprites/chrNNN.cg`; any `.png` or extra file is rejected. Legacy
   format 1 packages may additionally contain only the edited `sprites/*.png` files declared by the manifest. The
   only allowed target is `data/chrNNN/chrNNN.cg`; `.pat` targets are rejected. Safety flags must declare
   `gameplayDataModified=false`, `ha6Modified=false`, `scriptFilesModified=false`, `allowedTargetsOnly=true`.
   Relative paths are checked for traversal/absolute paths/Windows reserved names; sizes and SHA-256 hashes are
   verified; the rebuilt `.cg` is re-parsed and format 2 sprite IDs/dimensions must match its image slots. Legacy
   format 1 additionally verifies every declared PNG's hash/decode and pixel round-trip. An optional manifest
   palette must be exactly `palette.pal`, match its declared size/SHA-256 and parse as `.pal`.
4. **Write guards in MCP.** `reconstruct_build` refuses `original/`, `data/chrNNN` and `.ha6`/`.pat` output
   paths, requires explicit overwrite and confirmation. `variation_install` and `variation_restore_backup` require
   `confirm=true` and only operate under `<UNI2-IM>/Palettes/`; overwriting creates a backup under
   `<stateDir>/backups/<timestamp>/<Character>/<Name>` first. `variation_restore_backup` restores only those
   backups. `game_import_character` creates a new/empty project outside the game root and never writes game files;
   `bundle_validate` checks archives, manifests, palettes and every sprite read-only (`writes_performed=false`);
   `bundle_export`/`bundle_import` refuse game and `original/` paths, validate archive entries and PNGs before
   writing, support dry-run preview and require explicit overwrite plus confirmation flags before replacing bundle
   outputs or existing saved edits; import applies a declared `palette/palette.pal` or a consistent palette
   captured from indexed PNGs at used indices (with rollback if the palette write fails) and rejects mismatches as
   `palette_mismatch` / `palette_inconsistent`. `diagnostics_export` reads a project or validated package
   read-only and writes files only to its explicit output folder/zip outside the source and game `data/chrNNN`
   paths, refusing non-empty overwrite without confirmation. Bundle readers enforce entry/size limits and reject
   traversal, duplicates, symlinks, encryption, unsupported compression, ZIP64, bad CRCs and malformed/multi-member
   gzip.
5. **No shell tool, no arbitrary code execution in MCP.** The Lua automation sandbox removes `os`, `io`,
   `package`, `debug`, `require`, `load`, `dofile`, etc.; enforces a memory cap and instruction budget; is
   read-only (no writes, no process launch, no network). Runtime/sandbox errors become structured results, not
   crashes.
6. **No game process injection or memory patching.** The toolchain produces files (`.cg` variants and
   `.pal` palettes) and one hybrid UNI2-IM add-on built from `src/addon/` against the public add-on API v7 and
   Lua UI API (`addon.ini`, `menu.lua`, `Uni2ModSpritesAddon.dll`). It never patches UNI2-IM binaries or injects
   into the game process. The native DLL validates packages, writes `catalog.json`, copies a validated package's
   `.cg` into `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` and, when the package declares a valid palette, synthesizes and
   installs `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` atomically with it (never `_csel`/`_coloredit` palettes), and
   tracks managed `.cg`/`.pal` overrides in `state.json` so it never overwrites or removes pre-existing unmanaged
   files (an unmanaged `.cg` or `.pal` blocks the pair). It also consumes `diagnostics.request` and writes
   diagnostics only under its own `diagnostics/` folder, generating them on a low-priority background worker
   thread (no host callbacks from the worker; one export at a time). The Lua script only reads `catalog.json`/`state.json`,
   writes the add-on settings through the host API and creates `apply.request`/`rescan.request`/
   `diagnostics.request` signal files; it does not write `.cg`/`.pal` files or execute external commands.

## What can still go wrong

- **Malicious packages**: anyone can build a `.cg` with valid structure but undesirable art, or a custom
  `palette.pal` that recolours the character. Only install packages you trust.
- **Diagnostic exports**: diagnostics folders/zips contain derived sprite renders and palette indices from game
  content. Keep them outside the repository and share them deliberately.
- **Third-party add-on binaries**: release Mods include `Uni2ModSpritesAddon.dll` and `menu.lua` built from
  `src/addon/`; verify `SHA256SUMS.txt` from the release. Do not use DLLs/scripts from unknown sources. UNI2-IM
  itself is not bundled.
- **Local file permissions**: the CLI/editor write wherever you point `--out`/`--project`. Use dedicated output
  folders and keep backups of the game's `UNI2-IM/` folder before installing anything.
- **Add-on API drift**: the add-on targets UNI2-IM add-on API v7. If UNI2-IM changes or rejects the API version,
  the host skips the add-on; check the UNI2-IM log after upgrading UNI2-IM.

## Secrets, privacy and data handling

- The tool has no network code, telemetry or accounts.
- MCP audit logs store tool name, timestamp, success flag and argument summary; `script_text` is redacted
  (length + SHA-256). Logs live under `$UNI2_SPRITE_STATE_DIR` (default `~/.local/state/Uni2-ModSprites-Addon` on
  Linux, `%LOCALAPPDATA%/Uni2-ModSprites-Addon` on Windows) or `$UNI2_MCP_AUDIT_LOG`. Disable with `--no-audit`
  or `--audit-log ""`.
- Never put credentials or API keys into project files, MCP configs committed here, or prompts.

## Reporting a vulnerability

Contact the maintainer **MrWest** privately. Include reproduction steps and affected files; do not attach game
binaries.

## Repository hygiene

`.gitignore` excludes game files, builds, binaries, packages and inbox contents. CI runs `tools/check_repo.py`
which rejects game `.cg/.pat/.ha6/.pal` files, binaries, large files and unexpected package payloads in the
repository. Release artifacts are built by GitHub Actions from source; no game assets are uploaded.
