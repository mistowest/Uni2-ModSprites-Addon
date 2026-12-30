# `character_audit_report`

- **Server:** `uni2-mcp` / `uni2-mcp-characters` (domain `characters`)
- **Title:** Summarize compatibility audit report
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Read a JSON report produced by uni2-sprite-audit and return the per-character compatibility matrix rows, optional status filter, and status counts. Read-only.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `report_path` | `string` | yes | Path to the report.json written by uni2-sprite-audit |
| `status` | `string` | no | Optional exact status filter (e.g. 'suportado', 'parcialmente suportado', 'em investigacao') |

Schemas: [JSON schema](../schemas/tools/character_audit_report.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
