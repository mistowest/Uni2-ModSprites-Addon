# `variation_install`

- **Server:** `uni2-mcp` / `uni2-mcp-variations` (domain `variations`)
- **Title:** Install variation into UNI2-IM
- **Read-only:** no
- **Destructive:** yes
- **Idempotent:** no
- **Open world:** no (local files only)

## Description

Install a validated multi-file variation package into a UNI2-IM installation's Packs/ModSprites folder. Requires explicit confirm=true. If a variation with the same folder already exists, overwrite=true is required and the existing folder is backed up first so variation_restore_backup can recover it. Never modifies original game files under data/chrNNN.

## Writes

Copies a validated package into <uni2_im_root>/Packs/ModSprites/<Character>/<Name>/; backs up any replaced variation first; never writes game data/chrNNN files

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `confirm` | `boolean` | yes | Must be true: explicit authorization to install into UNI2-IM |
| `overwrite` | `boolean` | no | Replace an existing variation folder after backing it up (default false) |
| `package_dir` | `string` | yes |  |
| `uni2_im_root` | `string` | yes | UNI2-IM installation root (contains Packs/ModSprites/) |

Schemas: [JSON schema](../schemas/tools/variation_install.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
