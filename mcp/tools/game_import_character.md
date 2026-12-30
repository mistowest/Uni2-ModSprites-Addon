# `game_import_character`

- **Server:** `uni2-mcp` / `uni2-mcp-bundles` (domain `bundles`)
- **Title:** Import character from game installation
- **Read-only:** no
- **Destructive:** no
- **Idempotent:** no
- **Open world:** no (local files only)

## Description

Create a sprite editing project directly from a character found in the game installation (see game_list_characters). Copies the original .cg and optional .pal/.pat/.ha6 into the project's immutable original/ folder and optionally extracts all editable sprites. Use source to choose a specific candidate (source label, relative directory or absolute folder). The project_dir must be new or empty and must not be inside the game folder, data/chrNNN or UNI2-IM. Game files are never modified.

## Writes

Creates a new project directory with project.json, original/ copies and extracted/ sprites; reads game files without modifying them

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `character_id` | `string` | yes | Character id such as chr007 |
| `extract` | `boolean` | no | Extract all supported sprites immediately (default true) |
| `game_root` | `string` | yes | Game installation folder (or UNI2-IM/data folder) to read from |
| `name` | `string` | no | Optional project display name |
| `palette_path` | `string` | no | Optional custom UNI2-IM .pal to apply as the project palette |
| `project_dir` | `string` | yes | New or empty project directory outside the game folder |
| `source` | `string` | no | Optional candidate selection: source label (e.g. data or pack:sample), relative folder or absolute directory |

Schemas: [JSON schema](../schemas/tools/game_import_character.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
