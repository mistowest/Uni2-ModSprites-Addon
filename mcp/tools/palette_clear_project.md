# `palette_clear_project`

- **Server:** `uni2-mcp` / `uni2-mcp-palettes` (domain `palettes`)
- **Title:** Revert project to stock palette
- **Read-only:** no
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Remove the project's custom palette and fall back to the stock .pal row 0 (or the embedded .cg palette if no stock row exists). Saved sprite edits are unaffected.

## Writes

Removes <project_dir>/palette/palette.pal when present and updates project.json; never modifies original/

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `project_dir` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/palette_clear_project.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
