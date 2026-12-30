# `palette_write_custom`

- **Server:** `uni2-mcp` / `uni2-mcp-palettes` (domain `palettes`)
- **Title:** Create UNI2-IM custom .pal
- **Read-only:** no
- **Destructive:** no
- **Idempotent:** no
- **Open world:** no (local files only)

## Description

Create a UNI2-IM custom palette file from a stock .pal (row 0) or existing custom .pal plus RGB overrides for indices 1..255 (index 0 stays transparent). Writes only to an explicit non-game output path; existing files require overwrite=true and confirm_overwrite=true.

## Writes

Writes one UNI2-IM custom .pal file to output_path (never game data/chrNNN); existing files need overwrite+confirm_overwrite

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `base_pal_path` | `string` | yes | Stock .pal (uses row 0) or existing custom .pal |
| `colors` | `array` | yes |  |
| `confirm_overwrite` | `boolean` | no |  |
| `creator` | `string` | no |  |
| `description` | `string` | no |  |
| `name` | `string` | no |  |
| `output_path` | `string` | yes | Destination .pal file outside game data paths |
| `overwrite` | `boolean` | no |  |

Schemas: [JSON schema](../schemas/tools/palette_write_custom.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
