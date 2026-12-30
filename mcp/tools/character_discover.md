# `character_discover`

- **Server:** `uni2-mcp` / `uni2-mcp-characters` (domain `characters`)
- **Title:** Discover character files on disk
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Scan an assets folder for chrNNN directories (directly or under data/) and report which original .cg/.pal/.pat/.ha6 files exist with sizes and optional SHA-256 hashes. Read-only; never modifies files.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `assets_root` | `string` | yes | Folder containing chrNNN/ directories, or a data/ folder containing chrNNN/ |
| `include_hashes` | `boolean` | no | Compute SHA-256 for each present file (default false; slow on large archives) |

Schemas: [JSON schema](../schemas/tools/character_discover.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
