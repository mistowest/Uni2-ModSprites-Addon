# `variation_list`

- **Server:** `uni2-mcp` / `uni2-mcp-variations` (domain `variations`)
- **Title:** List installed variations and backups
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Enumerate installed variations under <uni2_im_root>/Packs/ModSprites/<Character>/<Variation>/manifest.json with validation status, and optionally recent overwrite backups stored in the MCP state directory. Read-only.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `include_backups` | `boolean` | no | Include backup packages created before overwrites (default true) |
| `max_backups` | `integer` | no | Maximum backup entries to list (default 20) |
| `uni2_im_root` | `string` | yes | UNI2-IM installation root (contains Packs/ModSprites/) |

Schemas: [JSON schema](../schemas/tools/variation_list.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
