# `sprite_list`

- **Server:** `uni2-mcp` / `uni2-mcp-sprites` (domain `sprites`)
- **Title:** List project sprites
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

List catalogued .cg sprites of a project with dimensions, editability, reference counts, animation/frame usage and modified status. Supports substring filtering, offset and limit pagination.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `editable_only` | `boolean` | no | Only editable sprites (default false) |
| `filter` | `string` | no | Case-insensitive substring matched against sprite id and name |
| `limit` | `integer` | no | Page size (default 100) |
| `offset` | `integer` | no | Skip this many matching sprites (default 0) |
| `only_modified` | `boolean` | no | Only sprites with a saved edit (default false) |
| `project_dir` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/sprite_list.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
