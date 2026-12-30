# `game_list_characters`

- **Server:** `uni2-mcp` / `uni2-mcp-bundles` (domain `bundles`)
- **Title:** List characters in a game installation
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Scan a UNI2 game installation or data folder for character files without modifying anything: checks <game_root>/chrNNN, <game_root>/data/chrNNN and <game_root>/UNI2-IM/Packs/*/data/chrNNN (also accepts UNI2-IM or Packs/data folders directly). Reports every candidate folder containing chrNNN.cg with sizes and optional SHA-256. Read-only.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `game_root` | `string` | yes | Game installation folder (or UNI2-IM/data folder) to scan read-only |
| `include_hashes` | `boolean` | no | Compute SHA-256 of each candidate .cg (default false; slow) |

Schemas: [JSON schema](../schemas/tools/game_list_characters.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
