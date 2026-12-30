# `animation_list`

- **Server:** `uni2-mcp` / `uni2-mcp-animations` (domain `animations`)
- **Title:** List animations/sequences
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

List .ha6 animation sequences mapped by the catalog with frame/layer/duration counts and unique .cg sprite counts. Supports case-insensitive substring filtering and pagination. Read-only.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `filter` | `string` | no | Case-insensitive substring over sequence id, code and name |
| `limit` | `integer` | no | Page size (default 100) |
| `offset` | `integer` | no | Skip this many matches (default 0) |
| `project_dir` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/animation_list.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
