# MCP Installation

The MCP servers are local stdio processes. Build them (or use the release zip / AppImage) and point your MCP
client at the executable. Read-only tools never write; write tools are annotated and validated; installs require `confirm=true`.

## 1. Get the binaries

- **Linux AppImage**: download `Uni2-ModSprites-Addon-<version>-x86_64.AppImage`, run it once to extract if your
  client cannot execute inside the AppImage (`--appimage-extract`), or build from source.
- **Windows zip**: `Uni2-ModSprites-Addon-<version>-windows-x64.zip` contains `uni2-mcp.exe` and the eleven
  `uni2-mcp-<domain>.exe` servers.
- **From source**:
  ```bash
  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
  cmake --build build
  ./build/uni2-mcp --list-tools
  ```

Use the unified `uni2-mcp` server for all 51 tools, or a domain binary (`uni2-mcp-projects`,
`uni2-mcp-formats`, …) / `uni2-mcp --domain variations` to expose a smaller toolset to an agent. The `bundles`
domain exposes game discovery/import, editable sprite bundle export/validation/inspect/import and
palette-index diagnostics export (`uni2-mcp-bundles`).

## 2. Environment variables

| Variable | Effect |
|---|---|
| `UNI2_SPRITE_KNOWLEDGE_ROOT` | Folder containing `index.json` (`<repo>/knowledge`, otherwise discovered) |
| `UNI2_SPRITE_STATE_DIR` | Base folder for the MCP audit log and install backups |
| `UNI2_MCP_AUDIT_LOG` | Explicit audit log path (empty string or `--no-audit` disables logging) |

## 3. Client configurations

Ready-to-edit examples are in [mcp/](mcp/):

- [mcp/claude_desktop_config.json](mcp/claude_desktop_config.json)
- [mcp/vscode_mcp.json](mcp/vscode_mcp.json)
- [mcp/cursor_mcp.json](mcp/cursor_mcp.json)
- [mcp/codex_config.toml](mcp/codex_config.toml)

Replace the executable path with your build/install location. Example (Claude Desktop style):

```json
{
  "mcpServers": {
    "uni2-modsprites-addon": {
      "command": "/home/you/Uni2-ModSprites-Addon/uni2-mcp",
      "args": [],
      "env": {
        "UNI2_SPRITE_KNOWLEDGE_ROOT": "/home/you/Uni2-ModSprites-Addon/knowledge"
      }
    }
  }
}
```

On Windows use `C:\\path\\uni2-mcp.exe` and double backslashes in JSON. For a single domain:

```json
{
  "mcpServers": {
    "uni2-sprites": { "command": "C:\\tools\\uni2-mcp-sprites.exe", "args": [] }
  }
}
```

## 4. Verify

```bash
./build/uni2-mcp --list-tools | head
printf '%s\n' '{"jsonrpc":"2.0","id":1,"method":"tools/list"}' | ./build/uni2-mcp
```

Then, from your client, call `character_list` (expect 28 characters) and `knowledge_search` with query
`cg` (expect format facts); `mcp/schemas/index.json` records the 51 tools and 11 domains.

## 5. Audit log and privacy

Tool calls append JSON lines to `~/.local/state/Uni2-ModSprites-Addon/mcp-audit.jsonl` (Linux) or
`%LOCALAPPDATA%\Uni2-ModSprites-Addon\mcp-audit.jsonl` (Windows). `script_text` arguments are redacted to length
and SHA-256. Start the server with `--no-audit` to disable logging. See [AI_SECURITY.md](AI_SECURITY.md).

## 6. Troubleshooting

| Symptom | Fix |
|---|---|
| Client shows no tools | Run `uni2-mcp --list-tools` directly; check the configured path |
| `knowledge_*` returns "knowledge index not found" | Set `UNI2_SPRITE_KNOWLEDGE_ROOT` to the `knowledge` folder (or install root) containing `index.json` |
| Permission denied on Linux | `chmod +x uni2-mcp` |
| AppImage cannot be spawned by the client | Extract it (`./App.AppImage --appimage-extract`) and point to `squashfs-root/usr/bin/uni2-mcp` |
