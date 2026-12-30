# `uni2-mcp-knowledge`

Binary `uni2-mcp-knowledge` exposes the **knowledge** domain (4 tools) over JSON-RPC 2.0
stdio. It is equivalent to `uni2-mcp --domain knowledge`. The unified `uni2-mcp` binary exposes all
51 tools across all domains.

## Tools

| Tool | Title | Read-only | Destructive |
|---|---|---|---|
| `knowledge_get_character` | Read character knowledge facts | yes | no |
| `knowledge_get_format` | Read format facts | yes | no |
| `knowledge_get_limitations` | Read known limitations | yes | no |
| `knowledge_search` | Search technical knowledge base | yes | no |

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
