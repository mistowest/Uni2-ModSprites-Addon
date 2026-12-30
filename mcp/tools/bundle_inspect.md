# `bundle_inspect`

- **Server:** `uni2-mcp` / `uni2-mcp-bundles` (domain `bundles`)
- **Title:** Inspect a sprite bundle
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Read and validate a sprite bundle (directory, zip, tar, tar.gz/tgz) without touching a project: parse manifest.json, verify paths and PNGs, report the manifest sprite table, file hashes, palette presence, whether PNGs were modified since export and non-fatal warnings. Read-only.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `bundle_path` | `string` | yes |  |
| `format` | `string` | no | Bundle format; inferred from bundle_path when omitted |

Schemas: [JSON schema](../schemas/tools/bundle_inspect.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
