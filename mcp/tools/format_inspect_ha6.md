# `format_inspect_ha6`

- **Server:** `uni2-mcp` / `uni2-mcp-formats` (domain `formats`)
- **Title:** Inspect .ha6 animation data
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Parse Hantei6DataFile (.ha6) read-only and report sequences, frames and layer counts. Optionally include layer details for the first sequences. Gameplay tables are skipped and .ha6 is never written.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `include_layers` | `boolean` | no | Include frame/layer details for included sequences (default false) |
| `max_sequences` | `integer` | no | Sequences to include (default 8) |
| `path` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/format_inspect_ha6.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
