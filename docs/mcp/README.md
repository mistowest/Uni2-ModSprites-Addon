# MCP client configurations

Ready-to-edit examples for pointing MCP clients at `uni2-mcp`. Replace the executable path
(`/opt/Uni2-ModSprites-Addon/uni2-mcp` on Linux, `C:\\Tools\\Uni2-ModSprites-Addon\\uni2-mcp.exe` on Windows)
with your build or install location. On Windows use double backslashes in JSON.

| Client | File | Notes |
|---|---|---|
| Claude Desktop | [claude_desktop_config.json](claude_desktop_config.json) | `mcpServers` map; merge into your existing config |
| VS Code | [vscode_mcp.json](vscode_mcp.json) | `.vscode/mcp.json` format using `servers` and `type: "stdio"` |
| Cursor | [cursor_mcp.json](cursor_mcp.json) | `.cursor/mcp.json` format using `mcpServers` |
| Codex CLI | [codex_config.toml](codex_config.toml) | `~/.codex/config.toml` `[mcp_servers.uni2-modsprites-addon]` table |

Use the unified `uni2-mcp` binary for all 51 tools, or a domain binary such as `uni2-mcp-variations` in place of
`uni2-mcp` to expose a smaller tool set to an agent.

Environment variables used in the examples:

- `UNI2_SPRITE_KNOWLEDGE_ROOT`: the `knowledge` folder containing `index.json` (or an install root with a
  `knowledge/index.json` subfolder); set it when the server is started from another working directory.
- `UNI2_SPRITE_STATE_DIR`: optional state folder for the audit log and install backups.
- `UNI2_UI_LANG`: editor UI only (not used by MCP servers, whose JSON contract is English).

See [MCP_INSTALLATION.md](../MCP_INSTALLATION.md) for verification and troubleshooting.
