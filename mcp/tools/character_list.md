# `character_list`

- **Server:** `uni2-mcp` / `uni2-mcp-characters` (domain `characters`)
- **Title:** List catalogued playable characters
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Return the static catalog of playable character ids (chr000..chr027), names and folder names known to the core. Read-only; does not scan disk and does not imply compatibility.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| _(no inputs)_ | | | |

Schemas: [JSON schema](../schemas/tools/character_list.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
