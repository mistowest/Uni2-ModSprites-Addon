# `palette_project_info`

- **Server:** `uni2-mcp` / `uni2-mcp-palettes` (domain `palettes`)
- **Title:** Inspect project palette
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Describe the active palette of a project: custom .pal vs stock/embedded mode, metadata, stock row count, unique colour count and a bounded sample of colour entries. Read-only.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `max_colors` | `integer` | no | Number of colour entries to return (default 32) |
| `project_dir` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/palette_project_info.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
