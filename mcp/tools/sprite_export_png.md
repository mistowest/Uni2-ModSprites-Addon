# `sprite_export_png`

- **Server:** `uni2-mcp` / `uni2-mcp-sprites` (domain `sprites`)
- **Title:** Export sprite preview PNG
- **Read-only:** no
- **Destructive:** no
- **Idempotent:** no
- **Open world:** no (local files only)

## Description

Export a sprite PNG to an explicit output path: by default a rendered RGBA preview (original, working/edited, or comparison); with indexed=true the raw 8-bit palette-indexed PNG suitable for external editing and sprite_import_png (scale 1, no background/compare). Existing files require both allow_overwrite=true and confirm_overwrite=true.

## Writes

Writes one rendered PNG to the explicit output_path (never overwrites without allow_overwrite+confirm_overwrite; never game data paths)

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `allow_overwrite` | `boolean` | no | Permit replacing an existing output file (default false) |
| `background` | `string` | no |  |
| `compare` | `boolean` | no |  |
| `confirm_overwrite` | `boolean` | no | Second explicit confirmation required together with allow_overwrite |
| `indexed` | `boolean` | no | Write the raw 8-bit palette-indexed PNG (for external editing / re-import) instead of a rendered preview (default false) |
| `output_path` | `string` | yes |  |
| `project_dir` | `string` | yes |  |
| `scale` | `integer` | no |  |
| `sprite_id` | `integer` | yes |  |
| `which` | `string` | no |  |

Schemas: [JSON schema](../schemas/tools/sprite_export_png.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
