# `knowledge_get_format`

- **Server:** `uni2-mcp` / `uni2-mcp-knowledge` (domain `knowledge`)
- **Title:** Read format facts
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Return the full knowledge facts documented for a game file format (tags/id matching e.g. cg, pal, pat, ha6). Read-only.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `format` | `string` | yes | Format name: cg, pal, pat or ha6 |
| `knowledge_root` | `string` | no |  |

Schemas: [JSON schema](../schemas/tools/knowledge_get_format.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
