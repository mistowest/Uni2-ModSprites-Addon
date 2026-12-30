# `reconstruct_verify`

- **Server:** `uni2-mcp` / `uni2-mcp-reconstruction` (domain `reconstruction`)
- **Title:** Verify reconstruction in memory
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Rebuild the .cg archive in memory from the immutable original plus saved sprite edits and verify it end-to-end (independent validation, round-trip, project round-trip, byte identity outside edited pixel spans). Reports hashes, changed bytes and bounded changed ranges without writing.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `max_ranges` | `integer` | no | Changed byte ranges to include (default 20) |
| `project_dir` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/reconstruct_verify.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
