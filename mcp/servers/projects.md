# `uni2-mcp-projects`

Binary `uni2-mcp-projects` exposes the **projects** domain (5 tools) over JSON-RPC 2.0
stdio. It is equivalent to `uni2-mcp --domain projects`. The unified `uni2-mcp` binary exposes all
51 tools across all domains.

## Tools

| Tool | Title | Read-only | Destructive |
|---|---|---|---|
| `audit_tail` | Read MCP audit log | yes | no |
| `project_create` | Create sprite project | no | no |
| `project_extract` | Extract project sprites | no | no |
| `project_info` | Inspect sprite project | yes | no |
| `project_integrity` | Verify project originals | yes | no |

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
