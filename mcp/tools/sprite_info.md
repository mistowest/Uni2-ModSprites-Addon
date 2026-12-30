# `sprite_info`

- **Server:** `uni2-mcp` / `uni2-mcp-sprites` (domain `sprites`)
- **Title:** Inspect one project sprite
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Return full metadata for one sprite: bounds, format, editability, modified status, files and its .ha6 animation/frame uses.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `include_usages` | `boolean` | no | Include bounded usage list and animation names (default true) |
| `project_dir` | `string` | yes |  |
| `sprite_id` | `integer` | yes |  |

Schemas: [JSON schema](../schemas/tools/sprite_info.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
