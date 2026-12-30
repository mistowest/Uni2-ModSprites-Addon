# `uni2-mcp-characters`

Binary `uni2-mcp-characters` exposes the **characters** domain (4 tools) over JSON-RPC 2.0
stdio. It is equivalent to `uni2-mcp --domain characters`. The unified `uni2-mcp` binary exposes all
51 tools across all domains.

## Tools

| Tool | Title | Read-only | Destructive |
|---|---|---|---|
| `character_audit_report` | Summarize compatibility audit report | yes | no |
| `character_discover` | Discover character files on disk | yes | no |
| `character_inspect` | Inspect one character's original files | yes | no |
| `character_list` | List catalogued playable characters | yes | no |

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
