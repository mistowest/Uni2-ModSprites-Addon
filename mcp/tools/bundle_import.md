# `bundle_import`

- **Server:** `uni2-mcp` / `uni2-mcp-bundles` (domain `bundles`)
- **Title:** Import sprite bundle into project
- **Read-only:** no
- **Destructive:** yes
- **Idempotent:** no
- **Open world:** no (local files only)

## Description

Validate and import a sprite bundle (directory, zip, tar, tar.gz/tgz) into a project's edits. Every entry is checked before any write (manifest, safe paths, PNG/index dimensions and editability); indexed PNG palettes must be consistent across sprites or match a declared palette/palette.pal; a declared or captured indexed palette switches the project to that custom palette before edits are normalized. Modified or RGBA PNGs (accept_rgba=true) are re-encoded as indexed PNGs. Existing edits that would change require allow_overwrite=true and confirm_overwrite=true. dry_run=true validates and reports the plan without writing. Bundle must match the project's character id.

## Writes

Writes <project_dir>/edits/sprites/NNNN.png, edits/index.json and palette/palette.pal after validating every bundle entry; never writes original/ or game files

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `accept_rgba` | `boolean` | no | Allow RGBA PNGs whose colors map losslessly back to palette indices (default false) |
| `allow_overwrite` | `boolean` | no | Allow replacing existing project edits when the bundle differs (default false) |
| `bundle_path` | `string` | yes |  |
| `confirm_overwrite` | `boolean` | no | Must also be true with allow_overwrite to replace existing edits |
| `dry_run` | `boolean` | no | Validate and classify without writing edits (default false) |
| `format` | `string` | no | Bundle format; inferred from bundle_path when omitted |
| `project_dir` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/bundle_import.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
