# `variation_build`

- **Server:** `uni2-mcp` / `uni2-mcp-variations` (domain `variations`)
- **Title:** Build Type B variation package
- **Read-only:** no
- **Destructive:** no
- **Idempotent:** no
- **Open world:** no (local files only)

## Description

Build and validate a compiled Type B sprite variation package from a project with saved edits: rebuilt full .cg archive, optional palette and manifest format 2 with sprite metadata, hashes and safety flags. When the project has optional original csel/ava templates, battle edits matched by image name also derive data/_csel/csel_chrNNN.cg and grpdat/Network/new/avater/ava_chrNNN.cg. Never target game data files directly; refuses existing package folders unless overwrite=true.

## Writes

Creates <output_root>/<CharacterFolder>/<Name>/{manifest.json,sprites/chrNNN.cg,sprites/csel_chrNNN.cg?,sprites/ava_chrNNN.cg?,palette.pal?} outside the game (manifest format 2)

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `author` | `string` | no |  |
| `description` | `string` | no |  |
| `id` | `string` | no | Optional slug (default derived from name) |
| `name` | `string` | yes | Display name and package folder name, e.g. 'Variant' |
| `output_root` | `string` | yes | Root folder that receives <CharacterFolder>/<Name>/ (not inside game data/chrNNN) |
| `overwrite` | `boolean` | no | Replace an existing package directory (default false) |
| `palette_override` | `string` | no | Optional UNI2-IM .pal path packaged instead of the project palette |
| `project_dir` | `string` | yes |  |
| `version` | `string` | no | Semantic-ish version string (default 1.0.0) |

Schemas: [JSON schema](../schemas/tools/variation_build.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
