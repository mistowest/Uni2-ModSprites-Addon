# `variation_restore_backup`

- **Server:** `uni2-mcp` / `uni2-mcp-variations` (domain `variations`)
- **Title:** Restore variation backup
- **Read-only:** no
- **Destructive:** yes
- **Idempotent:** no
- **Open world:** no (local files only)

## Description

Restore a previously backed-up variation package (for example backup_path returned by variation_install) back into UNI2-IM Packs/ModSprites. Requires explicit confirm=true; if the destination already exists, overwrite=true is required and the current variation is backed up first. Never modifies game data/chrNNN.

## Writes

Copies a validated backup package back into <uni2_im_root>/Packs/ModSprites/<Character>/<Name>/; backs up any replaced variation first

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `backup_dir` | `string` | yes | Backup package directory to restore |
| `confirm` | `boolean` | yes | Must be true: explicit authorization to modify UNI2-IM Packs/ModSprites |
| `overwrite` | `boolean` | no | Replace an existing variation folder after backing it up (default false) |
| `uni2_im_root` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/variation_restore_backup.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
