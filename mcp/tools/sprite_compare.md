# `sprite_compare`

- **Server:** `uni2-mcp` / `uni2-mcp-sprites` (domain `sprites`)
- **Title:** Compare original and edited sprite
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Compare the immutable original bitmap of a sprite with its current working bitmap (saved edit or original). Reports changed pixel count, bounding box and optional changed samples.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `max_samples` | `integer` | no | Maximum changed pixel samples (default 20) |
| `project_dir` | `string` | yes |  |
| `sprite_id` | `integer` | yes |  |

Schemas: [JSON schema](../schemas/tools/sprite_compare.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
