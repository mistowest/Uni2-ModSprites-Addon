# `uni2-mcp-variations`

Binary `uni2-mcp-variations` exposes the **variations** domain (5 tools) over JSON-RPC 2.0
stdio. It is equivalent to `uni2-mcp --domain variations`. The unified `uni2-mcp` binary exposes all
51 tools across all domains.

## Tools

| Tool | Title | Read-only | Destructive |
|---|---|---|---|
| `variation_build` | Build Type B variation package | no | no |
| `variation_install` | Install variation into UNI2-IM | no | yes |
| `variation_list` | List installed variations and backups | yes | no |
| `variation_restore_backup` | Restore variation backup | no | yes |
| `variation_validate` | Validate variation package | yes | no |

## Transport

Newline-delimited JSON-RPC or `Content-Length` framing. Supported methods: `initialize`,
`notifications/initialized`, `ping`, `tools/list`, `tools/call`. Every call is validated against its
JSON schema; write calls append an audit line unless `--no-audit` is passed.

## Notes

- All paths are local; the server makes no network requests.
- Tool notes live in [mcp/tools/](../tools/); the generated reference is
  [MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
- Registration in `ToolRegistry.cpp` uses domain filters; tests in `tests/integration/mcp_tests.cpp`
  cover both the unified and domain binaries.
