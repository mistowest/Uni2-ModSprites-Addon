# `format_inspect_cg`

- **Server:** `uni2-mcp` / `uni2-mcp-formats` (domain `formats`)
- **Title:** Inspect .cg archive
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Parse a BMP Cutter3 (.cg) archive read-only and report image counts, pixel bytes, page count, in-place safety flags and (optionally) a bounded list of image headers.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `include_images` | `boolean` | no | Include up to max_images image headers (default false) |
| `max_images` | `integer` | no | Maximum image headers to include (default 25) |
| `path` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/format_inspect_cg.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
