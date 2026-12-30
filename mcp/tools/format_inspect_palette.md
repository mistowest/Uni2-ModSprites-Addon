# `format_inspect_palette`

- **Server:** `uni2-mcp` / `uni2-mcp-formats` (domain `formats`)
- **Title:** Inspect .pal file
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Identify a stock character .pal (multiple rows after a 16-byte header) or a UNI2-IM custom .pal (raw row, UIPL/UI2E container) and return metadata plus a bounded sample of row colours.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `max_colors` | `integer` | no | How many colour entries of row 0 to sample (default 16) |
| `path` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/format_inspect_palette.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
