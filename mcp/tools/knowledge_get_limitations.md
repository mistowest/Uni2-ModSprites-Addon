# `knowledge_get_limitations`

- **Server:** `uni2-mcp` / `uni2-mcp-knowledge` (domain `knowledge`)
- **Title:** Read known limitations
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Return known technical limitations from the knowledge base, optionally filtered to a character (facts tagged with that character_id). Read-only.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `character_id` | `string` | no | Optional character filter such as chr007 |
| `knowledge_root` | `string` | no |  |
| `limit` | `integer` | no | Maximum facts (default 50) |

Schemas: [JSON schema](../schemas/tools/knowledge_get_limitations.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
