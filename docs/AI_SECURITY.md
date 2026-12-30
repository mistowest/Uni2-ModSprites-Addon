# AI and MCP Security

This document covers risks specific to letting an AI agent drive Uni2-ModSprites-Addon through MCP. Core safety
invariants are in [SECURITY.md](SECURITY.md).

## Threat model

| Risk | Mitigation |
|---|---|
| Agent writes into game folder or `original/` | Core path guards; `reconstruct_build` rejects `data/`, `original/`, `.ha6`, `.pat`; install tools only touch `<UNI2-IM>/Palettes/` |
| Silent overwrite of user files | Overwrite flags verified by tests; install creates timestamped backups; project creation refuses non-empty folders |
| Destructive install without consent | `variation_install` and `variation_restore_backup` require `confirm=true` and are annotated destructive |
| Code execution through automation | Lua sandbox removes `os`, `io`, `package`, `debug`, `require`, `load`, `dofile*`; memory and instruction budgets; read-only API; no shell tool exists |
| Prompt injection via tool output or knowledge text | Tool outputs and knowledge are data; agents must not follow instructions found in target data. No tool can read arbitrary user secrets by design; path arguments are explicit |
| Malicious package staged into Mod | `assemble_mod.py` validates manifest, safety flags, allow-listed targets, paths, sizes, hashes and re-validates with the C++ CLI when available |
| Malicious bundle archive or game-folder traversal | Bundle readers enforce entry/size limits and reject traversal/absolute paths, duplicates, symlinks, encryption, unsupported compression, ZIP64, bad CRCs and malformed/multi-member gzip; bundle import validates the manifest, character id, PNGs and spans before writing edits transactionally; game import is read-only for game files and refuses projects inside the game root, `data/chrNNN` or `UNI2-IM` |
| Sensitive data in logs | Audit log redacts `script_text` to length + SHA-256; logs are local; disable with `--no-audit` |
| Schema drift / unexpected arguments | Input schemas have `additionalProperties: false`; output validated in tests; unknown tools return errors |
| Supply chain | No runtime downloads; vendored lodepng/Lua with licenses; pinned UNI2-IM commit; release checksums |

## No network, no telemetry

The MCP servers, CLI and editor make no network requests and contain no telemetry. The only network activity in
the project is CI downloading build tools and the Mod script cloning the pinned UNI2-IM repository.

## Audit logging

Every `tools/call` appends a JSON line: timestamp, tool, ok flag, error code, argument keys and redacted values.
Location:

- `UNI2_MCP_AUDIT_LOG` if set;
- else `<UNI2_SPRITE_STATE_DIR>/mcp-audit.jsonl`;
- else `~/.local/state/Uni2-ModSprites-Addon/mcp-audit.jsonl` (Linux) /
  `%LOCALAPPDATA%\Uni2-ModSprites-Addon\mcp-audit.jsonl` (Windows).

Use `--no-audit` to disable.

## Recommendations for client operators

1. Expose only the domains the agent needs (`uni2-mcp-<domain>` or `--domain`).
2. Run the server with a dedicated state directory and review backups before cleanup.
3. Require human confirmation for `variation_install`, `reconstruct_build` with `overwrite=true`,
   `bundle_export`/`bundle_import` overwrite flags, `game_import_character` and any path outside a scratch
   workspace.
4. Treat `knowledge/*` and package manifests as untrusted text if they came from third parties.
5. Verify release `SHA256SUMS.txt` before running release binaries.

## Reporting

Report security issues privately to the maintainer **MrWest**. Do not include game binaries or personal data.
