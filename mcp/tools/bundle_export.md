# `bundle_export`

- **Server:** `uni2-mcp` / `uni2-mcp-bundles` (domain `bundles`)
- **Title:** Export editable sprite bundle
- **Read-only:** no
- **Destructive:** no
- **Idempotent:** no
- **Open world:** no (local files only)

## Description

Export editable sprites of a project as a portable bundle (directory, zip, tar, tar.gz/tgz) with raw indexed PNGs, manifest.json and optional custom palette. Sprites can be edited in any external image editor and re-imported with bundle_import. Never writes inside game data/chrNNN paths. Existing files or non-empty directories require overwrite=true and confirm_overwrite=true; directory bundles only replace empty folders or previous sprite bundles.

## Writes

Writes a directory, .zip, .tar, .tar.gz or .tgz sprite bundle to output_path (never game data/chrNNN); existing output needs overwrite+confirm_overwrite

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `confirm_overwrite` | `boolean` | no | Must also be true with overwrite to replace existing output |
| `format` | `string` | no | Bundle format; inferred from output_path when omitted |
| `include_palette` | `boolean` | no | Include the project custom palette when present (default true) |
| `only_modified` | `boolean` | no | Export only sprites with saved edits (default false) |
| `output_path` | `string` | yes | Destination file (.zip/.tar/.tar.gz/.tgz) or directory outside game data paths |
| `overwrite` | `boolean` | no | Allow replacing an existing bundle/output (default false) |
| `project_dir` | `string` | yes |  |
| `sprite_ids` | `array` | no | Optional subset of editable sprite ids (default: all editable sprites) |

Schemas: [JSON schema](../schemas/tools/bundle_export.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
