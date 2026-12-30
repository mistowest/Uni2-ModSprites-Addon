# `reconstruct_build`

- **Server:** `uni2-mcp` / `uni2-mcp-reconstruction` (domain `reconstruction`)
- **Title:** Rebuild and write .cg archive
- **Read-only:** no
- **Destructive:** yes
- **Idempotent:** no
- **Open world:** no (local files only)

## Description

Reconstruct the real .cg archive from the original and saved indexed sprite edits, validate and round-trip verify it, then write it to an explicit output_cg_path. Refuses game data/chrNNN paths, project original/ and .ha6/.pat targets; overwrites only with overwrite=true and confirm_overwrite=true.

## Writes

Writes one rebuilt .cg file to output_cg_path (never game data/chrNNN, never .ha6/.pat, never project original/); existing files need overwrite+confirm_overwrite

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `confirm_overwrite` | `boolean` | no | Second explicit confirmation for overwrite |
| `output_cg_path` | `string` | yes | Destination .cg file outside game data paths |
| `overwrite` | `boolean` | no | Allow replacing an existing output file (default false) |
| `project_dir` | `string` | yes |  |
| `verify` | `boolean` | no | Validate and round-trip before writing (default true) |

Schemas: [JSON schema](../schemas/tools/reconstruct_build.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
