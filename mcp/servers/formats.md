# `uni2-mcp-formats`

Binary `uni2-mcp-formats` exposes the **formats** domain (5 tools) over JSON-RPC 2.0
stdio. It is equivalent to `uni2-mcp --domain formats`. The unified `uni2-mcp` binary exposes all
51 tools across all domains.

## Tools

| Tool | Title | Read-only | Destructive |
|---|---|---|---|
| `format_inspect_cg` | Inspect .cg archive | yes | no |
| `format_inspect_cg_image` | Inspect one .cg image | yes | no |
| `format_inspect_ha6` | Inspect .ha6 animation data | yes | no |
| `format_inspect_palette` | Inspect .pal file | yes | no |
| `format_inspect_pat` | Inspect .pat archive | yes | no |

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
