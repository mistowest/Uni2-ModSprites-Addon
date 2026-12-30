# `sprite_edit_pixels`

- **Server:** `uni2-mcp` / `uni2-mcp-sprites` (domain `sprites`)
- **Title:** Paint sprite palette indices
- **Read-only:** no
- **Destructive:** no
- **Idempotent:** no
- **Open world:** no (local files only)

## Description

Edit the real sprite bitmap by setting palette indices at pixel coordinates. Applies changes on top of the current working image, preserves dimensions, rejects out-of-bounds coordinates/indices, and saves a validated indexed PNG edit in the project. Index 0 is transparent; never quantises colours.

## Writes

Writes edits/sprites/NNNN.png and updates edits/edits.json inside the project (original .cg and original/ untouched)

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `changes` | `array` | yes | Pixel changes in paint order; later entries override earlier ones at the same coordinate |
| `project_dir` | `string` | yes |  |
| `sprite_id` | `integer` | yes |  |

Schemas: [JSON schema](../schemas/tools/sprite_edit_pixels.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
