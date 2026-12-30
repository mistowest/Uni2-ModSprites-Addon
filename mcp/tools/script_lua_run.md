# `script_lua_run`

- **Server:** `uni2-mcp` / `uni2-mcp-scripts` (domain `scripts`)
- **Title:** Run sandboxed Lua inspection script
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Run a bounded, sandboxed Lua 5.4 script against a loaded project. Scripts get read-only helpers (log, fail, app.project/sprites/edited/palette/sprite_stats) and no os/io/package/debug or filesystem access. Provide exactly one of script_text or script_path. Returns logs, failures, exit_code, memory peak and instruction count; never modifies the project.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `instruction_budget` | `integer` | no | Approximate VM instruction budget (default 20000000) |
| `memory_mb` | `integer` | no | Lua memory limit in MiB (default 16) |
| `project_dir` | `string` | yes | Project directory containing project.json |
| `script_path` | `string` | no | Path to a .lua file (mutually exclusive with script_text) |
| `script_text` | `string` | no | Inline Lua source (mutually exclusive with script_path) |

Schemas: [JSON schema](../schemas/tools/script_lua_run.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
