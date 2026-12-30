# `format_inspect_pat`

- **Server:** `uni2-mcp` / `uni2-mcp-formats` (domain `formats`)
- **Title:** Inspect .pat archive
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Parse PAniDataFile (.pat) metadata read-only: counts of patterns, parts, atlases and bounded atlas headers. Texture payloads are not decoded and .pat is never written.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `max_items` | `integer` | no | Atlas entries to include (default 10) |
| `path` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/format_inspect_pat.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
