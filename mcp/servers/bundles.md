# `uni2-mcp-bundles`

Binary `uni2-mcp-bundles` exposes the **bundles** domain (7 tools) over JSON-RPC 2.0
stdio. It is equivalent to `uni2-mcp --domain bundles`. The unified `uni2-mcp` binary exposes all
51 tools across all domains.

## Tools

| Tool | Title | Read-only | Destructive |
|---|---|---|---|
| `bundle_export` | Export editable sprite bundle | no | no |
| `bundle_import` | Import sprite bundle into project | no | yes |
| `bundle_inspect` | Inspect a sprite bundle | yes | no |
| `bundle_validate` | Validate a sprite bundle against a project | yes | no |
| `diagnostics_export` | Export AI-oriented palette-index diagnostics | no | no |
| `game_import_character` | Import character from game installation | no | no |
| `game_list_characters` | List characters in a game installation | yes | no |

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
