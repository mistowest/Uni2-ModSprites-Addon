# `script_lua_capabilities`

- **Server:** `uni2-mcp` / `uni2-mcp-scripts` (domain `scripts`)
- **Title:** Describe Lua sandbox API
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Return the exact Lua sandbox globals, available and blocked libraries, configurable limits and a working example script. Read-only; intended for agents before calling script_lua_run.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| _(no inputs)_ | | | |

Schemas: [JSON schema](../schemas/tools/script_lua_capabilities.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
