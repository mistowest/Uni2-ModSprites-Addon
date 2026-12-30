# `knowledge_search`

- **Server:** `uni2-mcp` / `uni2-mcp-knowledge` (domain `knowledge`)
- **Title:** Search technical knowledge base
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Full-text search (all whitespace-separated terms must match, case-insensitive) over the shared knowledge/index.json facts about formats, characters and limitations. Optional category and character_id filters. Read-only.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `category` | `string` | no | Optional exact category filter (format, limitation, character, workflow, ...) |
| `character_id` | `string` | no | Optional character filter such as chr007 |
| `knowledge_root` | `string` | no | Folder containing index.json (default: env UNI2_SPRITE_KNOWLEDGE_ROOT, ./knowledge, or nearest ancestor knowledge/) |
| `limit` | `integer` | no | Maximum results (default 10) |
| `query` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/knowledge_search.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
