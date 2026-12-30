# `uni2-mcp-sprites`

Binary `uni2-mcp-sprites` exposes the **sprites** domain (8 tools) over JSON-RPC 2.0
stdio. It is equivalent to `uni2-mcp --domain sprites`. The unified `uni2-mcp` binary exposes all
51 tools across all domains.

## Tools

| Tool | Title | Read-only | Destructive |
|---|---|---|---|
| `sprite_compare` | Compare original and edited sprite | yes | no |
| `sprite_edit_pixels` | Paint sprite palette indices | no | no |
| `sprite_export_png` | Export sprite preview PNG | no | no |
| `sprite_import_png` | Import sprite PNG edit | no | no |
| `sprite_info` | Inspect one project sprite | yes | no |
| `sprite_list` | List project sprites | yes | no |
| `sprite_render` | Render sprite preview PNG | yes | no |
| `sprite_revert` | Revert sprite edits | no | no |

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
