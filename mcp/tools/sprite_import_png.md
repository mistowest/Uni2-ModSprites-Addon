# `sprite_import_png`

- **Server:** `uni2-mcp` / `uni2-mcp-sprites` (domain `sprites`)
- **Title:** Import sprite PNG edit
- **Read-only:** no
- **Destructive:** no
- **Idempotent:** no
- **Open world:** no (local files only)

## Description

Import an edited PNG over one sprite. An 8-bit palette-indexed PNG is required by default, preserving exact palette indices; set accept_rgba=true only for RGBA PNGs whose opaque colours map unambiguously onto the active palette. Dimensions must match; importing the original removes the edit.

## Writes

Writes edits/sprites/NNNN.png and updates edits/edits.json inside the project (original .cg and original/ untouched)

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `accept_rgba` | `boolean` | no | Also accept RGBA PNGs with exact unambiguous palette mapping (default false) |
| `png_path` | `string` | yes |  |
| `project_dir` | `string` | yes |  |
| `sprite_id` | `integer` | yes |  |

Schemas: [JSON schema](../schemas/tools/sprite_import_png.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
