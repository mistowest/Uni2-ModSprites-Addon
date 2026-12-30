# `bundle_validate`

- **Server:** `uni2-mcp` / `uni2-mcp-bundles` (domain `bundles`)
- **Title:** Validate a sprite bundle against a project
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Read-only validation of a sprite bundle (directory, zip, tar, tar.gz/tgz) against a project and its .cg before importing. Reports every issue instead of stopping at the first: archive/container safety, manifest schema and character id, palette declaration/files, unexpected or missing entries, per-sprite id range/editability/dimensions, manifest size/hash mismatches (warnings), PNG header/decode and 8-bit palette-indexed requirement, detailed RGBA diagnostics (semi-transparent pixels, colours missing from the active palette or matching multiple indices with samples), non-zero pixels outside the stored alignment spans with coordinates, an exact writeImage probe on a copy of the .cg and changed_pixels versus the original. Returns structured valid=false with all issues when the bundle is invalid; never writes project edits or bundle files.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `accept_rgba` | `boolean` | no | Treat RGBA PNGs as acceptable when they map exactly and unambiguously to active palette indices (default false) |
| `bundle_path` | `string` | yes |  |
| `format` | `string` | no | Bundle format; inferred from bundle_path when omitted |
| `project_dir` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/bundle_validate.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
