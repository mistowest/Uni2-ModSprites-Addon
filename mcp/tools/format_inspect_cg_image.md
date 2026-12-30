# `format_inspect_cg_image`

- **Server:** `uni2-mcp` / `uni2-mcp-formats` (domain `formats`)
- **Title:** Inspect one .cg image
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Read one image header from a .cg archive, list its alignment rectangles and byte spans, and decode its indexed pixels read-only (with an index histogram).

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `image_id` | `integer` | yes |  |
| `include_histogram` | `boolean` | no | Include nonzero index histogram entries (default true) |
| `path` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/format_inspect_cg_image.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
