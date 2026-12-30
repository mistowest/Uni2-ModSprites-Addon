# `sprite_render`

- **Server:** `uni2-mcp` / `uni2-mcp-sprites` (domain `sprites`)
- **Title:** Render sprite preview PNG
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Render a sprite (original, working, or side-by-side comparison) with palette preview, selected background and nearest-neighbour zoom. Returns PNG bytes as base64 plus dimensions and SHA-256.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `background` | `string` | no | Preview background (default checker) |
| `compare` | `boolean` | no | Render original and working side by side (default false) |
| `project_dir` | `string` | yes |  |
| `scale` | `integer` | no | Nearest-neighbour zoom factor (default 2) |
| `sprite_id` | `integer` | yes |  |
| `which` | `string` | no | Image to render when compare is false (default working) |

Schemas: [JSON schema](../schemas/tools/sprite_render.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
