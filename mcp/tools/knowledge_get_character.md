# `knowledge_get_character`

- **Server:** `uni2-mcp` / `uni2-mcp-knowledge` (domain `knowledge`)
- **Title:** Read character knowledge facts
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Return knowledge-base facts tagged with a character id (structural findings, limitations, validation evidence). Read-only.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `character_id` | `string` | yes | Character id such as chr007 |
| `knowledge_root` | `string` | no |  |

Schemas: [JSON schema](../schemas/tools/knowledge_get_character.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
