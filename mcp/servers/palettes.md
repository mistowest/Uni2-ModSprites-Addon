# `uni2-mcp-palettes`

Binary `uni2-mcp-palettes` exposes the **palettes** domain (4 tools) over JSON-RPC 2.0
stdio. It is equivalent to `uni2-mcp --domain palettes`. The unified `uni2-mcp` binary exposes all
51 tools across all domains.

## Tools

| Tool | Title | Read-only | Destructive |
|---|---|---|---|
| `palette_clear_project` | Revert project to stock palette | no | no |
| `palette_project_info` | Inspect project palette | yes | no |
| `palette_set_project` | Apply custom palette to project | no | no |
| `palette_write_custom` | Create UNI2-IM custom .pal | no | no |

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
