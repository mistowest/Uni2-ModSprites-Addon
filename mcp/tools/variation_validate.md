# `variation_validate`

- **Server:** `uni2-mcp` / `uni2-mcp-variations` (domain `variations`)
- **Title:** Validate variation package
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Strictly validate a Type B variation package directory: manifest schema (format 2 with up to three assets, battle data/chrNNN/chrNNN.cg plus optional data/_csel/csel_chrNNN.cg and grpdat/Network/new/avater/ava_chrNNN.cg; plus legacy format 1 PNG round-trip), allowed target paths, safe relative paths, sizes/hashes, archive parse, sprite metadata against .cg bounds, palette and absence of unexpected/PNG/gameplay files. Read-only.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `package_dir` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/variation_validate.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
