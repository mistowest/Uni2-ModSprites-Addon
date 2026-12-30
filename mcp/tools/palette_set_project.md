# `palette_set_project`

- **Server:** `uni2-mcp` / `uni2-mcp-palettes` (domain `palettes`)
- **Title:** Apply custom palette to project
- **Read-only:** no
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Apply a UNI2-IM custom .pal file as the project's active palette (saved in palette/palette.pal and referenced by project.json). Sprites are stored as palette indices, so saved edits are preserved; previews and future variation packages use the new palette. Read-only on the source .pal.

## Writes

Writes <project_dir>/palette/palette.pal and updates project.json; never modifies original/

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `pal_path` | `string` | yes | Custom .pal file to apply |
| `project_dir` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/palette_set_project.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
