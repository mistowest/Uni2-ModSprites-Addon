# `reconstruct_validate`

- **Server:** `uni2-mcp` / `uni2-mcp-reconstruction` (domain `reconstruction`)
- **Title:** Validate project for reconstruction
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Validate that a project's originals match project.json hashes, its saved sprite edits are dimensionally consistent, and its .cg archive is in-place safe. Read-only: performs no reconstruction and writes nothing.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `project_dir` | `string` | yes | Project directory containing project.json |

Schemas: [JSON schema](../schemas/tools/reconstruct_validate.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
