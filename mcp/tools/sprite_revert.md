# `sprite_revert`

- **Server:** `uni2-mcp` / `uni2-mcp-sprites` (domain `sprites`)
- **Title:** Revert sprite edits
- **Read-only:** no
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Revert one sprite (sprite_id) or every edited sprite (all=true) to the original .cg bitmap by deleting its saved edit and updating edits/edits.json.

## Writes

Removes one or all files under edits/sprites/ and updates edits/edits.json (recovery to original)

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `all` | `boolean` | no | Revert every edited sprite (default false) |
| `project_dir` | `string` | yes |  |
| `sprite_id` | `integer` | no |  |

Schemas: [JSON schema](../schemas/tools/sprite_revert.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
