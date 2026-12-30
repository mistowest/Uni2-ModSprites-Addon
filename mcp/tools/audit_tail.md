# `audit_tail`

- **Server:** `uni2-mcp` / `uni2-mcp-projects` (domain `projects`)
- **Title:** Read MCP audit log
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Return the most recent entries of the local MCP write audit log (JSON Lines). Every non-read-only tool call is recorded with timestamp, server, arguments and result summary.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `limit` | `integer` | no | Number of newest entries to return (default 50) |

Schemas: [JSON schema](../schemas/tools/audit_tail.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
