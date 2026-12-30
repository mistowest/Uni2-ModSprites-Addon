# `character_inspect`

- **Server:** `uni2-mcp` / `uni2-mcp-characters` (domain `characters`)
- **Title:** Inspect one character's original files
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Locate one character's original files (by assets_root + character_id or explicit character_dir) and build the full read-only catalog: .cg image/editability/safety stats, sprite-to-animation usage from .ha6, .pat metadata counts and stock palette rows. Fails with a clear message when a file cannot be parsed. Does not imply in-game validation.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `assets_root` | `string` | no | Assets root containing chrNNN/ or data/chrNNN/; required unless character_dir is given |
| `character_dir` | `string` | no | Direct path to the folder containing chrNNN.cg/.pal/.pat/.ha6 (overrides assets_root lookup) |
| `character_id` | `string` | yes | Character id such as chr007 |
| `include_hashes` | `boolean` | no | Include SHA-256 of original files (default false) |
| `max_sequences` | `integer` | no | Sequences to include (default 10) |

Schemas: [JSON schema](../schemas/tools/character_inspect.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
