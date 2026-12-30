# `variation_validate`

- **Server:** `uni2-mcp` / `uni2-mcp-variations` (domain `variations`)
- **Title:** Validate variation package
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Strictly validate a Type B variation package directory: manifest schema, allowed target paths, safe relative paths, sizes/hashes, archive parse, PNG/index round-trip, palette and absence of unexpected/gameplay files. Read-only.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `package_dir` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/variation_validate.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
